/* Test the kernel's actual allocation and page-table code with a RAM array.
   Only the transient page window and TLB invalidation are simulated. */
#include "../native/frames.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { RAM_PAGES=257 };
static U64 ram[RAM_PAGES][512], root[512];
static U64 invalidations;
static void flush(U64 address){
    assert(address%PAGE==0);
    invalidations++;
}
static volatile U64 *window(U64 frame){
    if(frame==ROOT) return root;
    assert(frame%PAGE==0 && frame/PAGE<RAM_PAGES);
    return frame?ram[frame/PAGE]:NULL;
}
#define HOST_MEMORY_TEST
#include "../native/pages.h"

static Frames f;
static Boot b;

static void reset(unsigned n){
    memset(root,0,sizeof root);
    memset(ram,0xa5,sizeof ram);
    b.count=1;
    b.rows[0]=(Row){PAGE,(U64)n*PAGE,FREE,0};
    assert(frames_init(&f,&b));
}
static void ranges(void){
    reset(1);
    b.count=4;
    b.rows[1]=(Row){2*PAGE,PAGE,RESERVED,0};
    b.rows[2]=(Row){8*PAGE,65*PAGE,FREE,0};
    b.rows[3]=(Row){1ULL<<40,3*PAGE,FREE,0};
    assert(frames_init(&f,&b) && f.total==69);
    assert(fragmentation(&f).runs==3 && fragmentation(&f).largest==65);
    assert(frame_take(&f)==PAGE);
    for(U64 i=8;i<73;i++) assert(frame_take(&f)==i*PAGE);
    for(U64 i=0;i<3;i++) assert(frame_take(&f)==(1ULL<<40)+i*PAGE);
    assert(!frame_take(&f) && !frame_release(&f,0));
    assert(!frame_release(&f,2*PAGE) && !frame_release(&f,3*PAGE));
    assert(!frame_release(&f,PAGE+1) && !frame_release(&f,ROOT));
    assert(frame_release(&f,72*PAGE) && !frame_release(&f,72*PAGE));
    assert(frame_take(&f)==72*PAGE && !frame_take(&f));
    b.rows[3].base=65*PAGE;
    assert(!frames_init(&f,&b) && !frame_take(&f));
    b.rows[3].base=1ULL<<40;
    b.rows[3].length=(U64)MAX_FRAMES*PAGE;
    assert(!frames_init(&f,&b));
    b.count=1;
    b.rows[0]=(Row){BASE,PAGE,FREE,0};
    assert(!frames_init(&f,&b));
    b.rows[0]=(Row){1ULL<<40,(U64)MAX_FRAMES*PAGE,FREE,0};
    assert(frames_init(&f,&b) && f.available==MAX_FRAMES);
}

static void boundaries(void){
    reset(64);
    U64 invalid[]={0,BASE,STACK,ROOT,WINDOW,HEAP-1,HEAP+1,HEAP+SLOT_SIZE,
                   LIMIT,UINT64_MAX-PAGE+1};
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;i++){
        U64 a=invalid[i];
        assert(!page_create(&f,a,true) && !page_destroy(&f,a));
        assert(!page_protect(a,true) && !page_lookup(a));
    }
    U64 valid[]={HEAP,HEAP+PAGE,HEAP+(1ULL<<21),HEAP+(1ULL<<30),HEAP+SLOT_SIZE-PAGE};
    for(unsigned i=0;i<5;i++){
        U64 pa=page_create(&f,valid[i],true);
        assert(pa && page_lookup(valid[i])==(pa|NOEXEC|3));
        assert(!page_create(&f,valid[i],false));
        for(unsigned j=0;j<512;j++) assert(!window(pa)[j]);
        window(pa)[0]=i+1;
        assert(page_protect(valid[i],false) && page_lookup(valid[i])==(pa|NOEXEC|1));
    }
    for(unsigned i=0;i<5;i++){
        assert(window(page_lookup(valid[i])&ADDRESS)[0]==i+1);
        assert(page_destroy(&f,valid[i]) && !page_lookup(valid[i]));
        assert(!page_destroy(&f,valid[i]));
    }
    assert(f.available==64 && invalidations>=15 && !root[HEAP>>39]);
    U64 pa=page_create(&f,HEAP,true);
    assert(pa && !window(pa)[0]);
    assert(page_destroy(&f,HEAP));
}

static void exhaustion(void){
    for(unsigned n=1;n<4;n++){
        reset(n);
        assert(!page_create(&f,HEAP,true));
        assert(f.available==n && !root[HEAP>>39] && !f.used[0]);
    }
    for(unsigned n=4;n<7;n++){
        reset(n);
        U64 a=page_create(&f,HEAP,true);
        assert(a);
        window(a)[0]=0x1234;
        assert(!page_create(&f,HEAP+(1ULL<<30),true));
        assert(f.available==n-4 && (page_lookup(HEAP)&ADDRESS)==a && window(a)[0]==0x1234);
        assert(page_destroy(&f,HEAP) && f.available==n);
    }
}

static void stress(void){
    reset(256);
    U64 model[128]={0};
    U32 seed=172;
    for(unsigned i=0;i<50000;i++){
        seed=seed*1664525u+1013904223u;
        U32 slot=seed>>25;
        U64 va=HEAP+(U64)(slot/16)*(1ULL<<30)+(slot%16)*PAGE;
        if(!model[slot]){
            U64 pa=page_create(&f,va,true);
            assert(pa && !window(pa)[0]);
            window(pa)[0]=slot+1;
            model[slot]=pa|3|NOEXEC;
        }else if(seed&1){
            assert(page_destroy(&f,va));
            model[slot]=0;
        }else{
            model[slot]^=WRITE;
            assert(page_protect(va,(model[slot]&WRITE)!=0));
        }
        assert(page_lookup(va)==model[slot]);
        if(model[slot]) assert(window(model[slot]&ADDRESS)[0]==slot+1);
    }
    for(unsigned i=0;i<128;i++) if(model[i])
        assert(page_destroy(&f,HEAP+(U64)(i/16)*(1ULL<<30)+(i%16)*PAGE));
    assert(f.available==256);
}

int main(void){
    ranges();
    boundaries();
    exhaustion();
    stress();
    puts("Frames, paging, permissions, rollback and 50000 mixed operations OK");
}
