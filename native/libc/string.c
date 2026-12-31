#include "string.h"
#include <stdint.h>

/* Freestanding byte operations. Never lower these loops to recursive calls. */
void *memset(void *dst,int value,size_t count){
    volatile unsigned char *p=dst;
    while(count--) *p++=(unsigned char)value;
    return dst;
}
void *memcpy(void *dst,const void *src,size_t count){
    volatile unsigned char *p=dst;
    const unsigned char *q=src;
    while(count--) *p++=*q++;
    return dst;
}
void *memmove(void *dst,const void *src,size_t count){
    volatile unsigned char *p=dst;
    const unsigned char *q=src;
    if((uintptr_t)dst<=(uintptr_t)src){
        for(size_t i=0;i<count;i++) p[i]=q[i];
    }else while(count){count--;p[count]=q[count];}
    return dst;
}
int memcmp(const void *a,const void *b,size_t n){
    const unsigned char *p=a,*q=b;
    for(size_t i=0;i<n;i++) if(p[i]!=q[i]) return (int)p[i]-q[i];
    return 0;
}
size_t strlen(const char *text){
    size_t n=0;
    while(text[n]) n++;
    return n;
}
