#pragma once
#include "boot.h"

typedef struct {
    U64 base, bytes;
    U32 width, height, stride, format;
} Display;
_Static_assert(sizeof(Display)==32,"SUNBOOT v2 display");

static inline U64 display_span(Display d){
    return (d.bytes+PAGE-1)&~4095ULL;
}
static inline bool display_valid(Display d){
    return d.width && d.height && d.width<=4096 && d.height<=4096 &&
           d.stride>=d.width && d.stride<=8192 && d.format<=1 &&
           d.base>=END && !(d.base%PAGE) && d.base<LIMIT &&
           d.bytes<=32*1024*1024 && d.bytes>=4ULL*d.stride*d.height &&
           display_span(d)<=LIMIT-d.base;
}
/* Call only after validating the v2 length and record count. */
static inline Display display_info(const Boot *b){
    Display d;
    const Byte *src=(const Byte *)b+b->size-sizeof d;
    for(unsigned i=0;i<sizeof d;i++) ((Byte *)&d)[i]=src[i];
    return d;
}
