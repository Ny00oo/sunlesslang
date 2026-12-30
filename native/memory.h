#pragma once
#include "pages.h"
#include "faults.h"

static inline U64 ticks(void){
    U32 lo,hi;
    __asm__ volatile("lfence; rdtsc; lfence":"=a"(lo),"=d"(hi)::"memory");
    return ((U64)hi<<32)|lo;
}
static void number(U64 v){
    char buf[21];
    unsigned n=0;
    do {buf[n++]=(char)('0'+v%10); v/=10;} while(v);
    while(n) putch(buf[--n]);
    putch(' ');
}
static void require_memory(bool ok){
    if(!ok){
        logline("SUNLESS:MEMORY-ERROR");
        stop(4);
    }
}

/* Reserve all raw frames without writing guest RAM. Measure a contiguous
   batch, then punch alternating holes and restore the original state. */
static void physical_test(Frames *f){
    Fragmentation before=fragmentation(f);
    require_memory(f->total>=2048);
    U64 start=ticks();
    for(unsigned i=0;i<1024;i++) require_memory(frame_take(f)!=0);
    U64 elapsed=ticks()-start;
    while(f->available) require_memory(frame_take(f)!=0);
    require_memory(!frame_take(f) && !frame_release(f,BASE) && !frame_release(f,ROOT));
    /* Leave three frames for a four-frame mapping. No partial branch or
       leaked reservation may survive the failure. */
    unsigned released=0;
    for(U32 i=0;i<f->pools && released<3;i++){
        Pool p=f->ranges[i];
        for(U32 j=0;j<p.count && released<3;j++,released++)
            require_memory(frame_release(f,p.base+j*PAGE));
    }
    require_memory(!page_create(f,HEAP,true) && f->available==3 && !page_lookup(HEAP));
    for(unsigned j=0;j<3;j++) require_memory(frame_take(f)!=0);
    for(U32 i=0;i<f->pools;i++){
        Pool p=f->ranges[i];
        for(U32 j=0;j<p.count;j+=2) require_memory(frame_release(f,p.base+(U64)j*PAGE));
    }
    Fragmentation holes=fragmentation(f);
    require_memory(holes.largest==1 && holes.runs==f->available);
    for(U32 i=0;i<f->pools;i++){
        Pool p=f->ranges[i];
        for(U32 j=1;j<p.count;j+=2) require_memory(frame_release(f,p.base+(U64)j*PAGE));
    }
    require_memory(f->available==f->total && !frame_release(f,f->ranges[0].base));
    logline("SUNLESS:PHYSICAL");
    number(f->total); number(before.runs); number(before.largest); number(holes.runs);
    number(elapsed); logline("");
}

static void memory_test(const Boot *b){
    Frames *f=(Frames *)STATE;
    require_memory(frames_init(f,b));
    install_root(b);
    install_interrupts();
    physical_test(f);
    require_memory(!page_create(f,BASE,true) && !page_create(f,HEAP+1,true));
    U64 frame=page_create(f,HEAP,true);
    require_memory(frame && !page_create(f,HEAP,true));
    volatile Byte *data=(volatile Byte *)HEAP;
    for(unsigned i=0;i<PAGE;i++) require_memory(data[i]==0);
    data[0]=0xc3; data[PAGE-1]=42;
    require_memory(expect_fault(probe_store,BASE,BASE,3));
    require_memory(expect_fault(probe_fetch,HEAP,HEAP,17));
    require_memory(page_protect(HEAP,false));
    require_memory(expect_fault(probe_store,HEAP,HEAP,3) && data[0]==0xc3);
    require_memory(page_protect(HEAP,true));
    data[0]=73;
    require_memory(expect_fault(probe_stack,STACK,STACK-8,2));
    logline("SUNLESS:GUARD");
    U64 second=HEAP+(1ULL<<30);
    require_memory(page_create(f,second,true)!=0);
    *(volatile U64 *)second=12345;
    require_memory(page_destroy(f,HEAP) && !page_destroy(f,HEAP));
    require_memory(expect_fault(probe_store,HEAP,HEAP,2));
    require_memory(!page_lookup(HEAP) && *(volatile U64 *)second==12345);
    require_memory(page_create(f,HEAP,true)==frame);
    for(unsigned i=0;i<PAGE;i++) require_memory(data[i]==0);
    require_memory(page_destroy(f,HEAP) && page_destroy(f,second));
    require_memory(f->available==f->total && !page_lookup(second));
    logline("SUNLESS:MEMORY");
}
