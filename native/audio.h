#pragma once
#include "boot.h"

/* SFX1: magic, little-endian Hz and duration in 10 ms ticks. */
static inline bool sound_valid(U32 hz,U32 ticks){
    return hz>=120 && hz<=3000 && ticks>=2 && ticks<=50;
}
static inline U32 sound_decode(const Byte *b,unsigned n){
    if(n!=8 || !b || b[0]!='S' || b[1]!='F' || b[2]!='X' || b[3]!='1') return 0;
    U32 hz=b[4]+256u*b[5],ticks=b[6]+256u*b[7];
    return sound_valid(hz,ticks)?(ticks<<16)|hz:0;
}
