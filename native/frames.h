#pragma once
#include "boot.h"

/* One bit per usable 4 KiB frame, concatenated across holes in the map.
   Raw frames are private to the kernel. Zero before installing a leaf. */
enum { MAX_FRAMES = 16*1024*1024/4 };
typedef struct {
    U64 base;
    U32 first, count;
} Pool;
typedef struct {
    U32 total, available, pools, hint;
    Pool ranges[MAX_ROWS];
    U64 used[MAX_FRAMES/64];
} Frames;
_Static_assert(sizeof(Frames)<=TRAPS-STATE,"frame metadata");
_Static_assert(END<=WINDOW,"low mapping size");

static inline bool frames_init(Frames *f,const Boot *b){
    f->total=f->available=f->pools=f->hint=0;
    if(!b->count || b->count>MAX_ROWS) return false;
    U64 previous=0;
    for(U32 i=0;i<b->count;i++){
        Row r=b->rows[i];
        if(!r.length || (r.base|r.length)%PAGE || r.base<previous ||
           r.base>=LIMIT || r.length>LIMIT-r.base || r.flags || r.type>DISPLAY) return false;
        previous=r.base+r.length;
        if(r.type!=FREE) continue;
        U64 count=r.length/PAGE;
        if(!r.base || (r.base<END && previous>BASE) || count>MAX_FRAMES-f->total)
            return false;
        f->ranges[f->pools++]=(Pool){r.base,f->total,(U32)count};
        f->total+=(U32)count;
    }
    for(U32 i=0;i<(f->total+63)/64;i++) f->used[i]=0;
    f->available=f->total;
    return f->total!=0;
}

static inline U64 frame_take(Frames *f){
    if(!f->available) return 0;
    while(f->used[f->hint]==UINT64_MAX) f->hint++;
    U32 bit=(U32)__builtin_ctzll(~f->used[f->hint]);
    U32 id=64*f->hint+bit;
    U32 lo=0,hi=f->pools;
    while(lo+1<hi){
        U32 mid=(lo+hi)/2;
        if(f->ranges[mid].first<=id) lo=mid;
        else hi=mid;
    }
    f->used[f->hint]|=1ULL<<bit;
    f->available--;
    return f->ranges[lo].base+(U64)(id-f->ranges[lo].first)*PAGE;
}

static inline bool frame_release(Frames *f,U64 address){
    if(!address || address%PAGE || f->available==f->total) return false;
    U32 lo=0,hi=f->pools;
    while(lo+1<hi){
        U32 mid=(lo+hi)/2;
        if(f->ranges[mid].base<=address) lo=mid;
        else hi=mid;
    }
    Pool p=f->ranges[lo];
    U64 index=(address-p.base)/PAGE;
    if(index>=p.count) return false;
    U32 id=p.first+(U32)index, word=id/64;
    U64 mask=1ULL<<(id%64);
    if(!(f->used[word]&mask)) return false;
    f->used[word]&=~mask;
    if(word<f->hint) f->hint=word;
    f->available++;
    return true;
}

typedef struct { U32 runs, largest; } Fragmentation;
static inline Fragmentation fragmentation(const Frames *f){
    Fragmentation result={0,0};
    for(U32 i=0;i<f->pools;i++){
        Pool p=f->ranges[i];
        U32 run=0;
        for(U32 j=p.first;j<p.first+p.count;j++){
            if(f->used[j/64]&(1ULL<<(j%64))) run=0;
            else{
                if(!run++) result.runs++;
                if(run>result.largest) result.largest=run;
            }
        }
    }
    return result;
}
