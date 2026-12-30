/* Deterministic host tests for the same bounded clock code used by IRQ0. */
#include "../native/timers.h"
#include <assert.h>
#include <stdio.h>

static void lifecycle(void){
    Clock c={0};
    assert(!alarm_start(&c,0,1));
    U64 a=alarm_start(&c,3,0);
    U64 b=alarm_start(&c,3,4);
    U64 d=alarm_start(&c,3,3);
    assert(a && b && d);
    assert(!alarm_take(&c,a,false));
    clock_irq(&c);
    clock_irq(&c);
    assert(!alarm_take(&c,a,false));
    assert(alarm_take(&c,d,true));
    clock_irq(&c);
    assert(alarm_take(&c,a,false)==1);
    assert(!alarm_take(&c,a,true) && !alarm_take(&c,d,false));
    U64 replacement=alarm_start(&c,1,1);
    assert(replacement && replacement!=a && !alarm_take(&c,a,true));
    for(unsigned i=0;i<12;i++) clock_irq(&c);
    assert(alarm_take(&c,b,false)==4);
    assert(!alarm_take(&c,b,false));
    assert(alarm_take(&c,replacement,false)==12);
    clock_irq(&c);
    assert(alarm_take(&c,replacement,true));
    assert(!alarm_take(&c,replacement,false));
}

static void capacity(void){
    Clock c={0};
    U64 ids[ALARMS];
    for(unsigned i=0;i<ALARMS;i++){
        ids[i]=alarm_start(&c,1,0);
        assert(ids[i]);
    }
    assert(!alarm_start(&c,1,1));
    clock_irq(&c);
    assert(!alarm_start(&c,1,0)); /* pending one-shots remain readable */
    for(unsigned i=0;i<ALARMS;i++) assert(alarm_take(&c,ids[i],false)==1);
    assert(alarm_start(&c,1,0));
}

static void limits(void){
    Clock c={.ticks=UINT64_MAX-2,.ns=UINT64_MAX-1,.serial=UINT64_MAX-1};
    assert(!alarm_start(&c,3,0));
    U64 id=alarm_start(&c,1,2);
    assert(id==UINT64_MAX && !alarm_start(&c,1,0));
    clock_irq(&c);
    assert(c.ns==UINT64_MAX && alarm_take(&c,id,false)==1);
    assert(!alarm_take(&c,id,true));
    clock_irq(&c);
    clock_irq(&c);
    assert(c.ns==UINT64_MAX && c.ticks==UINT64_MAX && !alarm_start(&c,1,0));
    assert(saturated_add(UINT64_MAX,1)==UINT64_MAX);
}

static void cadence(void){
    Clock c={0};
    U64 id=alarm_start(&c,7,13);
    for(U64 n=1;n<=1000000;n++){
        U64 last=c.ns;
        clock_irq(&c);
        assert(c.ns>last && c.ticks==n && c.remainder<PIT_HZ);
        assert(c.ns==n*11932ULL*1000000000ULL/1193182ULL);
    }
    assert(alarm_take(&c,id,false)==1+(1000000-7)/13);
}

int main(void){
    lifecycle();
    capacity();
    limits();
    cadence();
    puts("PIT cadence, 1000000 ticks, periodic backlog, cancellation and overflow OK");
}
