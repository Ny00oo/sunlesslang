#pragma once
#include "clock.h"

static void check_irq(bool condition){
    if(!condition){
        logline("SUNLESS:IRQ-ERROR");
        stop(5);
    }
}

static void time_test(void){
    __asm__ volatile("int3":::"memory");
    check_irq(IRQ_STATE->breakpoint==1);
    check_irq(expect_fault(probe_invalid,0,0,0));
    check_irq(expect_fault(probe_divide,0,0,0));
    logline("SUNLESS:EXCEPTIONS");
#ifdef UNEXPECTED_FAULT
    __asm__ volatile("ud2");
#endif
    pic_start();
    /* Software injection exercises both spurious paths without a device. */
    __asm__ volatile("int $39; int $47":::"memory");
    check_irq(IRQ_STATE->spurious==2 && !CLOCK->ticks);
    U64 once=timer_after(3,0);
    U64 repeat=timer_after(2,2);
    U64 cancelled=timer_after(1,1);
    check_irq(once && repeat && timer_cancel(cancelled));
    check_irq(!irq_enabled() && !wait_until_ns(1) && !irq_enabled());
    U64 sentinel;
    /* Force asynchronous entry in a register-only busy loop, no HLT or
       cooperative call. IRQ0 must restore the interrupted register state. */
    __asm__ volatile(
        "mov $0x12345678,%%r11\nsti\n"
        "1: pause\ncmpq $2,(%1)\njb 1b\ncli\nmov %%r11,%0"
        :"=r"(sentinel):"r"((U64)CLOCK_BASE):"r11","cc","memory");
    check_irq(sentinel==0x12345678 && CLOCK->ticks>=2);
    logline("SUNLESS:IRQ0");
    __asm__ volatile("sti":::"memory");
    U64 nested=irq_save();
    check_irq((nested&512) && monotonic_ns()>0 && !irq_enabled());
    irq_restore(nested);
    /* Mapping while IRQ0 is live must restore IF, even on failure. */
    Frames *f=(Frames *)STATE;
    check_irq(page_create(f,HEAP,true) && irq_enabled());
    check_irq(!page_create(f,HEAP,true) && irq_enabled());
    check_irq(page_destroy(f,HEAP) && irq_enabled() && f->available==f->total);
    U64 last=monotonic_ns();
    for(unsigned i=0;i<10;i++){
        check_irq(wait_until_ns(last+1) && irq_enabled());
        U64 now=monotonic_ns();
        check_irq(now>last);
        last=now;
    }
    irq_save();
    U64 wakes=IRQ_STATE->wakes;
    last=monotonic_ns();
    out8(0x21,255);
    check_irq(in8(0x21)==255 && in8(0xa1)==255);
    U64 count=CLOCK->ticks;
    check_irq(count==IRQ_STATE->delivered && wakes>0);
    check_irq(timer_read(once)==1 && !timer_read(once));
    check_irq(!timer_read(cancelled));
    U64 fired=timer_read(repeat);
    check_irq(fired==count/2 && timer_cancel(repeat));
    logline("SUNLESS:TIMER");
    number(count); number(last); number(wakes); number(fired);
    logline("");
}
