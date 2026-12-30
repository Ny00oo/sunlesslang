#pragma once
#include "boot.h"

typedef struct { U32 address,id,kind; } Pci;
typedef U32 (*ConfigRead)(U32,unsigned);
typedef struct { Pci items[64]; unsigned count; bool truncated; } Inventory;

/* Walk only firmware-numbered bridges. A bus is visited once even on cycles. */
static inline void enumerate(Inventory *inv,ConfigRead read){
    Byte buses[256]={0},seen[256]={1};
    unsigned pending=1;
    inv->count=0;
    inv->truncated=false;
    for(unsigned b=0;b<pending;b++) for(unsigned dev=0;dev<32;dev++){
        unsigned functions=1;
        for(unsigned fn=0;fn<functions;fn++){
            U32 a=((U32)buses[b]<<16)|(dev<<11)|(fn<<8);
            U32 id=read(a,0);
            if((id&65535)==65535) continue;
            if(!fn && (read(a,12)&0x800000)) functions=8;
            U32 kind=read(a,8)>>8;
            if((kind>>8)==0x0604){
                U32 routes=read(a,24);
                Byte child=routes>>8;
                if(!seen[child] && child<=(Byte)(routes>>16)){
                    seen[child]=1;
                    buses[pending++]=child;
                }
            }
            if(inv->count<64) inv->items[inv->count++]=(Pci){a,id,kind};
            else inv->truncated=true;
        }
    }
}
static inline bool present_pci(const Inventory *inv,Pci p){
    for(unsigned i=0;i<inv->count;i++){
        Pci q=inv->items[i];
        if(p.address==q.address && p.id==q.id && p.kind==q.kind) return true;
    }
    return false;
}

static inline unsigned le16(const Byte *p){return p[0]+256u*p[1];}
static inline bool usb_device(const Byte *p,unsigned n,unsigned packet){
    return n==18 && p[0]==18 && p[1]==1 && p[7]==packet &&
           le16(p+8) && le16(p+8)!=65535 && p[17]!=0;
}
/* Supported profile: one boot HID interface with one interrupt IN endpoint. */
static inline bool usb_hid(const Byte *p,unsigned n){
    if(n<9 || n>256 || p[0]!=9 || p[1]!=2 || le16(p+2)!=n ||
       p[4]!=1 || !p[5] || !(p[7]&128)) return false;
    unsigned stage=0;
    for(unsigned i=9;i<n;){
        if(n-i<2 || p[i]<2 || p[i]>n-i) return false;
        const Byte *r=p+i;
        if(stage==0 && r[1]==4 && r[0]==9 && !r[2] && !r[3] && r[4]==1 &&
           r[5]==3 && r[6]==1 && (r[7]==1 || r[7]==2)) stage++;
        else if(stage==1 && r[1]==33 && r[0]==9 && r[5]==1 && r[6]==34 && le16(r+7)) stage++;
        else if(stage==2 && r[1]==5 && r[0]==7 && (r[2]&0xf0)==128 && (r[2]&15) &&
                r[3]==3 && le16(r+4) && le16(r+4)<=64 && r[6]) stage++;
        else return false;
        i+=r[0];
    }
    return stage==3;
}
