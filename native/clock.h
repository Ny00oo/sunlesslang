#pragma once
#include "faults.h"

/* Elapsed time since PIT activation, excluding undelivered ticks.
   Expirations are consumed by foreground code, never callbacks in IRQ0. */
static inline U64 monotonic_ns(void){
    U64 flags=irq_save();
    U64 ns=CLOCK->ns;
    irq_restore(flags);
    return ns;
}
static inline U64 timer_after(U64 delay_ticks,U64 period_ticks){
    U64 flags=irq_save();
    U64 id=alarm_start(CLOCK,delay_ticks,period_ticks);
    irq_restore(flags);
    return id;
}
static inline U64 timer_read(U64 id){
    U64 flags=irq_save();
    U64 n=alarm_take(CLOCK,id,false);
    irq_restore(flags);
    return n;
}
static inline bool timer_cancel(U64 id){
    U64 flags=irq_save();
    bool result=alarm_take(CLOCK,id,true)!=0;
    irq_restore(flags);
    return result;
}

/* Return false instead of blocking inside an IRQ-disabled region.
   STI's one-instruction shadow closes the check-to-halt race. */
static inline bool wait_until_ns(U64 deadline){
    U64 flags=irq_save();
    while(CLOCK->ns<deadline){
        if(!(flags&512) || (in8(0x21)&1)){
            irq_restore(flags);
            return false;
        }
        __asm__ volatile("sti; hlt; cli":::"memory");
        IRQ_STATE->wakes++;
    }
    irq_restore(flags);
    return true;
}
