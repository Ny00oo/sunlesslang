#pragma once
#include "boot.h"
static U32 noise(U32 i){
    i^=i>>16; i*=0x7feb352du; i^=i>>15; i*=0x846ca68bu;
    return i^(i>>16);
}
static U32 blend(U32 a,U32 b,int n,int scale){
    U32 c=0;
    for(int shift=0;shift<=16;shift+=8){
        int l=(a>>shift)&255,r=(b>>shift)&255;
        c|=(U32)((l*(scale-n)+r*n)/scale)<<shift;
    }
    return c;
}
