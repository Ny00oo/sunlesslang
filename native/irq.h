#pragma once
#include "boot.h"

/* Local exclusion, not an SMP lock. Nesting preserves the caller's IF. */
#ifdef HOST_MEMORY_TEST
static inline U64 irq_save(void){ return 0; }
static inline void irq_restore(U64 flags){ (void)flags; }
#else
static inline U64 irq_save(void){
    U64 flags;
    __asm__ volatile("pushfq; pop %0; cli":"=r"(flags)::"memory");
    return flags;
}
static inline void irq_restore(U64 flags){
    if(flags&512) __asm__ volatile("sti":::"memory");
}

static inline bool irq_enabled(void){
    U64 flags;
    __asm__ volatile("pushfq; pop %0":"=r"(flags)::"memory");
    return (flags&512)!=0;
}
#endif
