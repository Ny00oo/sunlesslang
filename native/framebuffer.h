#pragma once
#include "display.h"
#include "../runtime/frame.h"

/* Convert canonical XRGB8888 into the two packed, directly writable GOP
   formats. The caller owns an aperture matching d. Do not write padding. */
static inline bool present(Display d,volatile U32 *output,FrameView src,U32 *digest){
    if(!display_valid(d) || !output || !src.pixels || !digest ||
       src.width<=0 || src.height<=0 || src.stride<src.width ||
       src.stride>8192 || src.height>4096) return false;
    U32 hash=2166136261u;
    for(U32 y=0;y<d.height;y++){
        const U32 *row=src.pixels+(y*(U32)src.height/d.height)*src.stride;
        for(U32 x=0;x<d.width;x++){
            U32 rgb=row[x*(U32)src.width/d.width]&0xffffff;
            output[y*d.stride+x]=d.format?rgb:
                ((rgb&255)<<16)|(rgb&0xff00)|(rgb>>16);
            hash=(hash^rgb)*16777619u;
        }
    }
    *digest=hash;
    return true;
}
