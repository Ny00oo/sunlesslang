#pragma once
#include "boot.h"
#include <string.h>

/* Caller-owned scratch storage. Marks belong to a single owner and lifetime. */
typedef struct { Byte *base; size_t size,used; } Scratch;
static inline void *scratch_take(Scratch *a,size_t count,size_t width){
    if(!a->base || (uintptr_t)a->base%16 || !count || !width || count>SIZE_MAX/width ||
       a->used>a->size || a->used>SIZE_MAX-15) return NULL;
    size_t offset=(a->used+15)&~(size_t)15;
    if(offset>a->size || count*width>a->size-offset) return NULL;
    a->used=offset+count*width;
    return memset(a->base+offset,0,count*width);
}
static inline bool scratch_rewind(Scratch *a,size_t mark){
    if(!a->base || a->used>a->size || mark>a->used) return false;
    volatile Byte *p=a->base;
    while(a->used>mark) p[--a->used]=0;
    return true;
}

/* Explicit lengths. Reject embedded NUL, overlong forms and non-scalars. */
static inline bool text_valid(const Byte *text,size_t n){
    if(!text && n) return false;
    for(size_t i=0;i<n;){
        U32 c=text[i++];
        if(!c) return false;
        if(c<128) continue;
        if(c<194 || c>244) return false;
        unsigned extra=c<224?1:c<240?2:3;
        if(extra>n-i) return false;
        c&=63u>>extra;
        for(unsigned j=0;j<extra;j++){
            Byte b=text[i++];
            if((b&192)!=128) return false;
            c=c*64+(b&63);
        }
        if((extra==2 && c<2048) || (extra==3 && c<65536) ||
           (c>=0xd800 && c<=0xdfff) || c>0x10ffff) return false;
    }
    return true;
}
static inline U32 integer_sqrt(U64 n){
    U64 root=0;
    for(U64 bit=1ULL<<31;bit;bit>>=1){
        U64 candidate=root|bit;
        if(candidate*candidate<=n) root=candidate;
    }
    return (U32)root;
}
/* Reproducible game randomness, never a secret or a capability ID. */
static inline U32 game_random(U32 *seed){
    U32 x=*seed?*seed:1;
    x^=x<<13; x^=x>>17; x^=x<<5;
    return *seed=x;
}
