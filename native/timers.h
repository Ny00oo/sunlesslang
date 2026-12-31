#pragma once
#include "boot.h"

/* Single CPU. All mutations and multi-field reads require IRQs masked.
   A tick is a delivered PIT interrupt, not a wall-clock measurement. */
enum { PIT_HZ=1193182, PIT_DIV=11932, ALARMS=32 };
typedef struct {
    U64 id, deadline, period, pending;
} Alarm;
typedef struct {
    U64 ticks, ns, remainder, serial;
    Alarm alarms[ALARMS];
    U64 save_until,sound_end;
    U32 cue;
} Clock;
_Static_assert(sizeof(Clock)<=PAGE,"timer storage");

static inline U64 saturated_add(U64 a,U64 b){
    return UINT64_MAX-a<b?UINT64_MAX:a+b;
}

/* Return zero on invalid delay, deadline overflow or pool exhaustion.
   IDs never wrap, so a stale ID cannot cancel a later alarm. */
static inline U64 alarm_start(volatile Clock *clock,U64 delay,U64 period){
    if(!delay || clock->serial==UINT64_MAX || delay>UINT64_MAX-clock->ticks) return 0;
    for(unsigned i=0;i<ALARMS;i++){
        volatile Alarm *a=&clock->alarms[i];
        if(a->id) continue;
        a->deadline=clock->ticks+delay;
        a->period=period;
        a->pending=0;
        a->id=++clock->serial;
        return a->id;
    }
    return 0;
}
static inline U64 alarm_take(volatile Clock *clock,U64 id,bool cancel){
    if(!id) return 0;
    for(unsigned i=0;i<ALARMS;i++){
        volatile Alarm *a=&clock->alarms[i];
        if(a->id!=id) continue;
        U64 count=a->pending;
        a->pending=0;
        if(cancel || (count && !a->period)) a->id=0;
        return cancel?1:count;
    }
    return 0;
}

static inline void clock_irq(volatile Clock *clock){
    if(clock->ticks==UINT64_MAX) return;
    U64 now=++clock->ticks;
    U64 numerator=clock->remainder+1000000000ULL*PIT_DIV;
    clock->ns=saturated_add(clock->ns,numerator/PIT_HZ);
    clock->remainder=numerator%PIT_HZ;
    for(unsigned i=0;i<ALARMS;i++){
        volatile Alarm *a=&clock->alarms[i];
        if(!a->id || now!=a->deadline) continue;
        a->pending=saturated_add(a->pending,1);
        if(a->period>UINT64_MAX-now) a->period=0;
        a->deadline=now+a->period;
    }
}
