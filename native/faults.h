#pragma once
#include "boot.h"

/* Minimal #PF gate for memory validation. IRQs stay masked throughout.
   An IST stack allows delivery even when RSP has reached the guard. */
typedef struct __attribute__((packed)) { uint16_t limit; U64 base; } DescriptorPtr;
typedef struct { U64 address, error, resume, seen; } Probe;
#define PROBE ((volatile Probe *)(TRAPS+PAGE))

extern void fault_entry(void);
extern void probe_store(U64,volatile Probe *);
extern void probe_fetch(U64,volatile Probe *);
extern void probe_stack(U64,volatile Probe *);

__asm__(
".text\n"
"probe_store:\n"
"lea 1f(%rip),%rax\nmov %rax,16(%rsi)\nmovb $0,(%rdi)\n1: ret\n"
"probe_fetch:\n"
"lea 2f(%rip),%rax\nmov %rax,16(%rsi)\njmp *%rdi\n2: ret\n"
"probe_stack:\n"
"mov %rsp,%r10\nlea 3f(%rip),%rax\nmov %rax,16(%rsi)\n"
"mov %rdi,%rsp\npushq %rax\n3: mov %r10,%rsp\nret\n"
"fault_entry:\n"
/* At entry: error, RIP, CS, flags, old RSP, old SS. */
"push %r10\npush %r11\n"
"mov %cr2,%rdi\nmov 16(%rsp),%rsi\n"
"call handle_fault\n"
"mov %rax,24(%rsp)\npop %r11\npop %r10\nadd $8,%rsp\niretq\n");

U64 handle_fault(U64 address,U64 error){
    if(!PROBE->resume || PROBE->seen || address!=PROBE->address || error!=PROBE->error){
        logline("SUNLESS:FAULT");
        stop(4);
    }
    PROBE->seen=1;
    U64 resume=PROBE->resume;
    PROBE->resume=0;
    return resume;
}

static void install_fault_gate(void){
    volatile U64 *gdt=(volatile U64 *)TRAPS;
    U64 tss=TRAPS+128, idt=TRAPS+512;
    gdt[1]=0x00af9a000000ffffULL;
    gdt[2]=0x00cf92000000ffffULL;
    gdt[3]=103|((tss&0xffffff)<<16)|(0x89ULL<<40)|((tss>>24&255)<<56);
    gdt[4]=tss>>32;
    /* IST1 at byte 36, I/O bitmap just beyond the TSS limit. */
    *(volatile U32 *)(tss+36)=END;
    *(volatile uint16_t *)(tss+102)=104;
    U64 handler=(U64)fault_entry;
    volatile U64 *gate=(volatile U64 *)(idt+14*16);
    gate[0]=(handler&65535)|(8ULL<<16)|(1ULL<<32)|(0x8eULL<<40)|
            ((handler&0xffff0000)<<32);
    gate[1]=handler>>32;
    DescriptorPtr gd={39,TRAPS},id={15*16-1,idt};
    __asm__ volatile(
        "lgdt %0\npushq $8\nlea 1f(%%rip),%%rax\npush %%rax\nlretq\n"
        "1: mov $16,%%eax\nmov %%ax,%%ss\nmov %%ax,%%ds\nmov %%ax,%%es\n"
        "mov $24,%%eax\nltr %%ax\nlidt %1"
        ::"m"(gd),"m"(id):"rax","memory");
}

static bool expect_fault(void (*fn)(U64,volatile Probe *),U64 arg,U64 address,U64 error){
    PROBE->address=address;
    PROBE->error=error;
    PROBE->seen=0;
    fn(arg,PROBE);
    PROBE->resume=0;
    return PROBE->seen==1;
}
