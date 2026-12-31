#pragma once
#include "vm_image.inc"

/* QEMU fw_cfg transport. The supervisor only handles bounded opaque bytes. */
static void fw_select(unsigned key){
    __asm__ volatile("outw %w0,%w1"::"a"(key),"d"(0x510):"memory");
}
static unsigned fw_read(unsigned count){
    unsigned v=0;
    while(count--) v=(v<<8)|in8(0x511);
    return v;
}
static bool vm_external(Byte *dst,unsigned *size,const char name[16],unsigned capacity){
    fw_select(0x19);
    unsigned count=fw_read(4);
    if(count>256) return false;
    for(unsigned i=0;i<count;i++){
        unsigned length=fw_read(4),key=fw_read(2);
        fw_read(2);
        bool match=true;
        for(unsigned j=0;j<56;j++){
            Byte c=in8(0x511);
            if(j<16 && c!=(Byte)name[j]) match=false;
        }
        if(!match) continue;
        *size=length;
        if(length<=capacity){
            fw_select(key);
            for(unsigned j=0;j<length;j++) dst[j]=in8(0x511);
        }
        return true;
    }
    return false;
}
static void run_user(Scheduler *s,Task *t){
    out8(0x21,0xfe);
    while(t->state!=DEAD){
        int next=pick(s,CLOCK->ticks);
        if(next==0) dispatch_task(0);
        else if(t->state!=DEAD) __asm__ volatile("sti; hlt; cli":::"memory");
    }
    out8(0x21,255);
}
static U32 run_task(bool audio,const Byte *plan,U32 game){
    unsigned size=0;
    Byte cue[8]={0};
    if(audio && !vm_external(cue,&size,"opt/sunless/sfx",sizeof cue)) return 0;
    Scheduler *s=RUN;
    task_check(!s->pages);
    spawn(0,vm_code,vm_code+sizeof vm_code,64);
    U64 a=arena(0);
    U64 *pt=(U64 *)(a+3*PAGE);
    Byte *input=(Byte *)(a+10*PAGE);
    bool external=plan || audio || (!game && vm_external(input,&size,"opt/sunless/slb",PAGE));
    if(plan){
        size=1024;
        for(unsigned j=0;j<size;j++) input[j]=plan[j];
    }
    if(audio) for(unsigned j=0;j<sizeof cue;j++) input[j]=cue[j];
    if(!external){
        size=sizeof example_slb;
        for(unsigned i=0;i<size;i++) input[i]=example_slb[i];
    }
    for(unsigned j=0;j<8;j++) pt[8+j]=(a+(10+j)*PAGE)|NOEXEC|(j?7:5);
    Task *t=s->tasks;
    t->cpu.di=size;
    t->cpu.si=game?game:(plan?2:audio);
    run_user(s,t);
    bool exited=t->cpu.vector==128 && t->cpu.ax==ABI && t->cpu.bx==EXIT_TASK;
    U32 status=exited?(U32)t->cpu.dx:10;
    U32 result=exited?(U32)t->cpu.cx:0, steps=exited?(U32)t->cpu.si:0;
    unsigned slices=t->slices;
    reap(0);
    for(unsigned j=0;j<TASK_PAGES*PAGE/8;j++) task_check(!((volatile U64 *)a)[j]);
    task_check(!s->pages && !t->rights && t->state==UNUSED);
    if(plan || game) return status?0:result;
    if(audio){
        logline("SFX RESULT");
        number(status);number(result);number(s->pages);logline("");
        return status?0:result;
    }
    logline("SUNLESS:VM");
    number(external); number(status);number(result);number(steps);number(slices);number(s->pages);
    logline("");
    if(external) stop(1);
    task_check(exited && status==0);
    return result;
}
static U32 launch_guest(bool audio,const Byte *plan){
    return run_task(audio,plan,0);
}
