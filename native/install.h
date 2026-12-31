#pragma once
#include "boot.h"

enum { INSTALL_SECTORS=16384 };
static inline bool install_empty(const Byte *target){
    const char tag[]="SUNLESS-EMPTY-1";
    for(unsigned i=0;i<512;i++)
        if(target[i]!=(i<sizeof tag?(Byte)tag[i]:0)) return false;
    return true;
}

/* Ring 3 receives only the two first sectors. No device addresses or DMA. */
static inline U32 install_plan(const Byte *pair,unsigned size){
    if(!pair || size!=1024 || !install_empty(pair+512)) return 0;
    const Byte header[]={0xeb,0x3c,0x90,'S','U','N','L','E','S','S',' ',
        0,2,1,1,0,2,0,2,0,64,0xf8,64,0};
    for(unsigned i=0;i<sizeof header;i++) if(pair[i]!=header[i]) return 0;
    if(pair[510]!=0x55 || pair[511]!=0xaa) return 0;
    return INSTALL_SECTORS;
}
