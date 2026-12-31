#pragma once
#include "scheduler.h"
#define RUN ((Scheduler *)RUN_STATE)
_Static_assert(TRAPS-TASK_POOL==TASKS*TASK_PAGES*PAGE,"private task pool");
extern void enter_user(Context *,U64,U64 *);

static U64 arena(unsigned i){return TASK_POOL+i*TASK_PAGES*PAGE;}
static void task_check(bool ok){
    if(!ok){logline("SUNLESS:TASK-ERROR");stop(8);}
}

/* Called with IF clear. The CPU has switched to RSP0 or the page fault IST.
   The low supervisor mapping is identical in each address space. */
U64 suspend_user(const Context *saved){
    Scheduler *s=RUN;
    task_check(s->current<TASKS);
    Task *t=s->tasks+s->current;
    U64 root;
    __asm__ volatile("mov %%cr3,%0; mov %1,%%cr3; clts":"=&r"(root):"r"((U64)ROOT):"memory");
    task_check(root==arena(s->current) && t->state==RUNNING &&
               saved->cs==51 && saved->ss==43);
    for(unsigned j=0;j<sizeof(Context);j++) ((Byte *)&t->cpu)[j]=((const Byte *)saved)[j];
    if(saved->vector>=32 && saved->vector<48){
        InterruptFrame f={.vector=saved->vector};
        interrupt_dispatch(&f);
    }else if(saved->vector==2 || saved->vector==8 || saved->vector==18) stop(8);
    return s->kernel_sp;
}

static void scrub(unsigned i){
    volatile U64 *p=(volatile U64 *)arena(i);
    for(unsigned j=0;j<TASK_PAGES*PAGE/8;j++) p[j]=0;
}
static void spawn(unsigned i,const Byte *start,const Byte *end,unsigned budget){
    U64 n=(U64)end-(U64)start;
    task_check(n && n<=4*PAGE && reserve_task(RUN,i,CLOCK->ticks,budget,100));
    scrub(i);
    U64 a=arena(i);
    U64 *table=(U64 *)a;
    /* Copy only supervisor entries. The code, data and stack use separate leaves. */
    for(unsigned j=0;j<512;j++) table[j]=((volatile U64 *)ROOT)[j]&~4ULL;
    table[1]=(a+PAGE)|7;
    table[512]=(a+2*PAGE)|7;
    table[1024]=(a+3*PAGE)|7;
    for(unsigned j=0;j*PAGE<n;j++) table[1536+j]=(a+(4+j)*PAGE)|5;
    table[1540]=(a+8*PAGE)|7|NOEXEC;
    table[1542]=(a+9*PAGE)|7|NOEXEC;
    for(unsigned j=0;j<n;j++) ((Byte *)(a+4*PAGE))[j]=start[j];
    Context *r=&RUN->tasks[i].cpu;
    r->ip=USER_CODE; r->sp=USER_TOP; r->cs=51; r->ss=43; r->flags=0x202;
    r->si=USER_DATA; r->di=token(&RUN->tasks[i],i);
}

static void reap(unsigned i){
    task_check(RUN->tasks[i].state==DEAD);
    scrub(i);
    release_task(RUN,i);
}
static void dispatch_task(unsigned i){
    Task *t=RUN->tasks+i;
    Context *r=&t->cpu;
    U64 stack=arena(i)+TASK_PAGES*PAGE;
    *(volatile U32 *)(TRAPS+132)=(U32)stack;
    /* Integer ABI only. Trap floating point/SIMD rather than sharing state. */
    U64 cr0;
    __asm__ volatile("mov %%cr0,%0":"=r"(cr0));
    __asm__ volatile("mov %0,%%cr0"::"r"(cr0|8):"memory");
    enter_user(r,arena(i),&RUN->kernel_sp);
    *(volatile U32 *)(TRAPS+132)=0;
    U64 now=CLOCK->ticks;
    if((r->ip<USER_CODE || r->ip>=USER_CODE+4*PAGE || r->sp<USER_TOP-PAGE || r->sp>USER_TOP) && r->vector>=32){
        t->state=DEAD;
        return;
    }
    if(r->vector>=32 && r->vector<48){
        ready(t,now);
    }else if(r->vector==128){
        bool ok=false;
        if(r->ax==ABI){
            switch(r->bx){
            case EXIT_TASK: t->state=DEAD;return;
            case YIELD_TASK: ok=true;break;
            case DELAY:
                if(r->dx && r->dx<=t->deadline && now<=t->deadline-r->dx){
                    t->wake=now+r->dx;
                    t->state=SLEEPING;
                    ok=true;
                }
                break;
            case SEND: case RECEIVE: case REPLY: case COLLECT:
                ok=message(RUN,i,(Byte *)(arena(i)+8*PAGE),now);
                break;
            }
        }
        r->ax=ok?(t->state==BLOCKED?1:0):UINT64_MAX;
        if(t->state==RUNNING) ready(t,now);
    }else t->state=DEAD;
}

/* Position-independent, integer-only payloads copied into private RX pages.
   Exit status in RDX is checked by the supervisor. */
#define PROGRAM(name) extern const Byte name[],name##_end[]
PROGRAM(spinner); PROGRAM(client); PROGRAM(server); PROGRAM(witness);
PROGRAM(bad_kernel); PROGRAM(bad_code); PROGRAM(bad_data); PROGRAM(bad_guard);
PROGRAM(bad_io); PROGRAM(bad_null); PROGRAM(bad_stack); PROGRAM(bad_fpu);
#define LAUNCH(i,name,b) spawn(i,name,name##_end,b)
#define CALL(n) "mov $1,%eax\nmov $" #n ",%ebx\nint $128\n"
#define FINISH "xor %edx,%edx\n" CALL(1) "ud2\n"
__asm__(
".pushsection .rodata,\"a\"\n"
"spinner:\nmovb $77,(%rsi)\n1: pause\njmp 1b\nspinner_end:\n"
"client:\ncmpb $0,(%rsi)\njne 9f\nmovb $42,(%rsi)\nmov $1,%edx\nmov $73,%ecx\n"
"mov $2,%eax\nmov $4,%ebx\nint $128\ncmp $-1,%rax\njne 9f\n"
"mov %rsi,%r10\nmov $0x2000000,%esi\n" CALL(4) "cmp $-1,%rax\njne 9f\nmov %r10,%rsi\n"
"inc %rdi\n" CALL(4) "cmp $-1,%rax\njne 9f\ndec %rdi\n"
"add $4095,%rsi\ninc %edx\n" CALL(4) "cmp $-1,%rax\njne 9f\n"
"sub $4095,%rsi\ndec %edx\n" CALL(4) "test %rax,%rax\njnz 9f\n"
"movb $99,(%rsi)\n2: mov $1,%edx\n" CALL(7)
"cmp $1,%rax\nje 2b\ntest %rax,%rax\njnz 9f\ncmp $73,%rcx\njne 9f\n"
"cmpb $43,(%rsi)\njne 9f\n"
FINISH "9: ud2\nclient_end:\n"
"server:\ncmpb $0,(%rsi)\njne 9f\n1: mov $1,%edx\n" CALL(5)
"cmp $1,%rax\nje 1b\ntest %rax,%rax\njnz 9f\ncmp $73,%rcx\njne 9f\n"
"cmpb $42,(%rsi)\njne 9f\nmov $6,%edx\n" CALL(3)
"cmpb $42,(%rsi)\njne 9f\nincb (%rsi)\nmov $1,%edx\n" CALL(6)
"test %rax,%rax\njnz 9f\nmov $5,%edx\n" CALL(3) FINISH "9: ud2\nserver_end:\n"
"witness:\nmov $2,%edx\n" CALL(3) "cmpb $0,(%rsi)\njne 9f\n" FINISH "9: ud2\nwitness_end:\n"
"bad_kernel:\nmov (%r8),%rax\nud2\nbad_kernel_end:\n"
"bad_code:\nmovb $0,-16384(%rsi)\nud2\nbad_code_end:\n"
"bad_data:\njmp *%rsi\nbad_data_end:\n"
"bad_guard:\nmovb $1,4096(%rsi)\nud2\nbad_guard_end:\n"
"bad_io:\ncli\nud2\nbad_io_end:\n"
"bad_null:\nxor %eax,%eax\nmov (%rax),%rax\nud2\nbad_null_end:\n"
"bad_stack:\nsub $8,%rsp\njmp *%rsp\nbad_stack_end:\n"
"bad_fpu:\nfnop\nud2\nbad_fpu_end:\n"
".popsection\n");

static void run_trial(unsigned expected,unsigned error){
    Scheduler *s=RUN;
    U64 start=CLOCK->ticks,max_wait=0;
    unsigned done=0,preemptions=0;
    while(s->pages){
        task_check(CLOCK->ticks-start<120);
        int next=pick(s,CLOCK->ticks);
        if(next>=0) dispatch_task((unsigned)next);
        if(next==0 && s->tasks[0].cpu.vector==32) preemptions++;
        for(unsigned i=0;i<TASKS;i++){
            Task *t=s->tasks+i;
            if(t->state!=DEAD) continue;
            if(t->wait_max>max_wait) max_wait=t->wait_max;
            if(!i){
                if(expected==32) task_check(preemptions==4 && !t->budget);
                else task_check(t->cpu.vector==expected && t->cpu.error==error);
            }else{
                task_check(t->cpu.vector==128 && t->cpu.bx==EXIT_TASK && !t->cpu.dx);
                task_check(done&1);
            }
            done|=1u<<i;
            reap(i);
        }
        if(next<0 && s->pages) __asm__ volatile("sti; hlt; cli":::"memory");
    }
    task_check(done==(expected==32?7u:3u) && !s->mail.count);
    number(expected); number(error); number(preemptions); number(max_wait);
    number(CLOCK->ticks-start); number(done);number(s->pages);logline("");
}
static void process_test(void){
    Scheduler *s=RUN;
    logline("SUNLESS:TASKS");
    out8(0x21,0xfe);
    LAUNCH(0,spinner,4);
    LAUNCH(1,server,48);
    LAUNCH(2,client,48);
    for(unsigned i=1;i<3;i++){
        s->tasks[i].type=MAILBOX;
        s->tasks[i].rights=i==1?RX:TX;
        s->tasks[i].partner=3-i;
    }
    run_trial(32,0);
#define FAULT_CASE(name,v,e) do { \
    s->cursor=1; LAUNCH(0,name,16); LAUNCH(1,witness,16); \
    s->tasks[0].cpu.r8=arena(1)+8*PAGE; run_trial(v,e); \
} while(0)
    FAULT_CASE(bad_kernel,14,5);
    FAULT_CASE(bad_code,14,7);
    FAULT_CASE(bad_data,14,21);
    FAULT_CASE(bad_guard,14,6);
    FAULT_CASE(bad_null,14,4);
    FAULT_CASE(bad_io,13,0);
    FAULT_CASE(bad_stack,14,21);
    FAULT_CASE(bad_fpu,7,0);
#undef FAULT_CASE
    out8(0x21,255);
    logline("SUNLESS:ISOLATED");
}


/* One bounded dispatch between device passes. Never sleep through a ready task. */
static inline bool service_tasks(void){
    if(!RUN->pages) return false;
    int i=pick(RUN,CLOCK->ticks);
    if(i>=0) dispatch_task((unsigned)i);
    for(unsigned j=0;j<TASKS;j++)
        if(RUN->tasks[j].state==DEAD) reap(j);
    return i>=0;
}
