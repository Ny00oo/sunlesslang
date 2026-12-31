#pragma once
#include "boot.h"
#include "timers.h"
#include "irq.h"

typedef struct __attribute__((packed)) { uint16_t limit; U64 base; } DescriptorPtr;
typedef struct { U64 address, error, resume, seen, vector; } Probe;
typedef struct {
    Probe probe;
    U64 spurious, breakpoint, delivered, wakes;
} InterruptState;
#define IRQ_STATE ((volatile InterruptState *)(TRAPS+512))
#define PROBE (&IRQ_STATE->probe)
#define CLOCK ((volatile Clock *)CLOCK_BASE)
_Static_assert(sizeof(InterruptState)<=PAGE-512,"interrupt state");

typedef struct { U64 vector,error,rip,cs,flags,rsp,ss; } InterruptFrame;
extern const Byte vector_table[];
extern void probe_store(U64,volatile Probe *);
extern void probe_fetch(U64,volatile Probe *);
extern void probe_stack(U64,volatile Probe *);
extern void probe_invalid(U64,volatile Probe *);
extern void probe_divide(U64,volatile Probe *);

__asm__(
".text\n"
"probe_store:\n"
"lea 1f(%rip),%rax\nmov %rax,16(%rsi)\nmovb $0,(%rdi)\n1: ret\n"
"probe_fetch:\n"
"lea 2f(%rip),%rax\nmov %rax,16(%rsi)\njmp *%rdi\n2: ret\n"
"probe_stack:\n"
"mov %rsp,%r10\nlea 3f(%rip),%rax\nmov %rax,16(%rsi)\n"
"mov %rdi,%rsp\npushq %rax\n3: mov %r10,%rsp\nret\n"
"probe_invalid:\n"
"lea 4f(%rip),%rax\nmov %rax,16(%rsi)\nud2\n4: ret\n"
"probe_divide:\n"
"lea 5f(%rip),%rax\nmov %rax,16(%rsi)\nxor %edx,%edx\ndiv %rdx\n5: ret\n"
/* Fixed 16-byte stubs. Supply a synthetic zero only for vectors which
   do not already carry a CPU error code. Only the ABI gate permits user entry. */
".balign 16\nvector_table:\n.set vec,0\n.rept 256\n"
".if vec!=8 && (vec<10 || vec>14) && vec!=17 && vec!=21 && vec!=29 && vec!=30\n"
"pushq $0\n.endif\n"
".byte 0x68\n.long vec\njmp irq_common\n.balign 16,0x90\n"
".set vec,vec+1\n.endr\n"
"irq_common:\n"
"cld\npush %rax\npush %rbx\npush %rcx\npush %rdx\npush %rsi\npush %rdi\npush %rbp\n"
"push %r8\npush %r9\npush %r10\npush %r11\npush %r12\npush %r13\npush %r14\npush %r15\n"
"testb $3,144(%rsp)\njnz user_trap\n"
"lea 120(%rsp),%rdi\ncall interrupt_dispatch\n"
"restore_regs:\n"
"pop %r15\npop %r14\npop %r13\npop %r12\npop %r11\npop %r10\npop %r9\npop %r8\n"
"pop %rbp\npop %rdi\npop %rsi\npop %rdx\npop %rcx\npop %rbx\npop %rax\n"
"add $16,%rsp\niretq\n"
/* Return to the suspended scheduler, never to a faulting user stack. */
"user_trap:\nmov %rsp,%rdi\ncall suspend_user\nmov %rax,%rsp\n"
"pop %r15\npop %r14\npop %r13\npop %r12\npop %rbp\npop %rbx\nret\n"
"enter_user:\npush %rbx\npush %rbp\npush %r12\npush %r13\npush %r14\npush %r15\n"
"mov %rsp,(%rdx)\nmov %rsi,%cr3\nmov %rdi,%rsp\njmp restore_regs\n");

static inline Byte in8(uint16_t port){
    Byte v;
    __asm__ volatile("inb %1,%0":"=a"(v):"Nd"(port));
    return v;
}
#include "speaker.h"
#include "ps2.h"

static void pic_start(void){
    out8(0x21,255); out8(0xa1,255);
    out8(0x20,0x11); out8(0xa0,0x11);
    out8(0x21,32); out8(0xa1,40);
    out8(0x21,4); out8(0xa1,2);
    out8(0x21,1); out8(0xa1,1);
    out8(0x21,255); out8(0xa1,255);
    out8(0x43,0x34); /* channel zero, low/high bytes, rate generator */
    out8(0x40,PIT_DIV&255); out8(0x40,PIT_DIV>>8);
    out8(0x21,0xfe); /* only IRQ0 */
}

static bool phantom(U64 vector){
    if(vector!=39 && vector!=47) return false;
    uint16_t port=vector==39?0x20:0xa0;
    out8(port,0x0b);
    if(in8(port)&128) return false;
    if(vector==47) out8(0x20,0x20);
    IRQ_STATE->spurious++;
    return true;
}

void interrupt_dispatch(InterruptFrame *frame){
    U64 v=frame->vector;
    if(v>=32 && v<48){
        if(phantom(v)) return;
        if(v==32){
            clock_irq(CLOCK);
            if(CLOCK->sound_end && CLOCK->ticks>=CLOCK->sound_end) speaker_stop();
            IRQ_STATE->delivered++;
        }else if(v==33 || v==44){
            ps2_irq();
        }else{
            uint16_t mask=v<40?0x21:0xa1;
            out8(mask,(Byte)(in8(mask)|(1u<<(v&7))));
        }
        if(v>=40) out8(0xa0,0x20);
        out8(0x20,0x20);
        return;
    }
    if(v==3 && !frame->error){
        IRQ_STATE->breakpoint++;
        return;
    }
    U64 address=0;
    if(v==14) __asm__ volatile("mov %%cr2,%0":"=r"(address));
    if((v==14 || v==6 || v==0) && PROBE->resume && !PROBE->seen &&
       v==PROBE->vector && address==PROBE->address && frame->error==PROBE->error){
        frame->rip=PROBE->resume;
        PROBE->resume=0;
        PROBE->seen=1;
        return;
    }
    logline("SUNLESS:FAULT");
    const char *hex="0123456789abcdef";
    putch(hex[(v>>4)&15]);
    putch(hex[v&15]);
    logline("");
    stop(4);
}

static void install_interrupts(void){
    volatile U64 *gdt=(volatile U64 *)TRAPS;
    U64 tss=TRAPS+128;
    gdt[1]=0x00af9a000000ffffULL;
    gdt[2]=0x00cf92000000ffffULL;
    gdt[3]=103|((tss&0xffffff)<<16)|(0x89ULL<<40)|((tss>>24&255)<<56);
    gdt[4]=tss>>32;
    gdt[5]=0x00cff2000000ffffULL;
    gdt[6]=0x00affa000000ffffULL;
    /* Independent 8 KiB IST stacks for #PF, #DF and NMI. */
    for(unsigned i=0;i<3;i++) *(volatile U32 *)(tss+36+8*i)=END-2*i*PAGE;
    *(volatile uint16_t *)(tss+102)=104;
    for(unsigned v=0;v<256;v++){
        U64 handler=(U64)vector_table+16*v;
        U64 ist=v==14?1:v==8?2:v==2?3:0;
        volatile U64 *gate=(volatile U64 *)(IDT+16ULL*v);
        gate[0]=(handler&65535)|(8ULL<<16)|(ist<<32)|((v==128?0xeeULL:0x8eULL)<<40)|
                ((handler&0xffff0000)<<32);
        gate[1]=handler>>32;
    }
    DescriptorPtr gd={55,TRAPS},id={4095,IDT};
    __asm__ volatile(
        "lgdt %0\npushq $8\nlea 1f(%%rip),%%rax\npush %%rax\nlretq\n"
        "1: mov $16,%%eax\nmov %%ax,%%ss\nmov %%ax,%%ds\nmov %%ax,%%es\n"
        "mov $24,%%eax\nltr %%ax\nlidt %1"
        ::"m"(gd),"m"(id):"rax","memory");
}

static bool expect_fault(void (*fn)(U64,volatile Probe *),U64 arg,U64 address,U64 error){
    PROBE->vector=fn==probe_invalid?6:fn==probe_divide?0:14;
    PROBE->address=address;
    PROBE->error=error;
    PROBE->seen=0;
    fn(arg,PROBE);
    PROBE->resume=0;
    return PROBE->seen==1;
}
