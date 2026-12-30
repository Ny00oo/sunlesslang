#pragma once
#include "display.h"

typedef struct {
    Byte ident[16];
    uint16_t type,machine;
    U32 version;
    U64 entry,ph,sh;
    U32 flags;
    uint16_t size,stride,count,shsize,shcount,names;
} Elf;
typedef struct { U32 type,flags; U64 off,va,pa,file,mem,align; } Segment;
_Static_assert(sizeof(Elf)==64 && sizeof(Segment)==56,"ELF64");

static inline bool decode_segments(const Byte *image,U64 size,Segment s[2]){
    if(size<sizeof(Elf)+2*sizeof(Segment)) return false;
    Elf header;
    for(U64 i=0;i<sizeof(Elf);i++) ((Byte *)&header)[i]=image[i];
    for(U64 i=0;i<2*sizeof(Segment);i++) ((Byte *)s)[i]=image[sizeof(Elf)+i];
    /* Strict static ELF subset. Validate every segment before copying. */
    const Elf *e=&header;
    if(e->ident[0]!=127 || e->ident[1]!='E' ||
       e->ident[2]!='L' || e->ident[3]!='F' || e->ident[4]!=2 ||
       e->ident[5]!=1 || e->ident[6]!=1 || e->machine!=62 || e->type!=2 ||
       e->version!=1 || e->entry!=BASE || e->ph!=64 || e->size!=64 ||
       e->stride!=56 || e->count!=2) return false;
    U64 prev=BASE;
    for(int i=0;i<2;i++){
        Segment p=s[i];
        if(p.type!=1 || p.flags!=(i?4u:5u) || p.align!=PAGE || p.va!=p.pa ||
           ((p.va|p.off)&(PAGE-1)) || p.va<prev || p.va>=INFO ||
           (!i && p.va!=BASE) || !p.file || p.file>p.mem || p.mem>INFO-p.va ||
           p.off<64+112 || p.off>size || p.file>size-p.off ||
           (i && p.off<s[0].off+s[0].file)) return false;
        prev=p.va+p.mem;
    }
    return true;
}

/* The initial direct map has a stricter layout than generic SUNBOOT v1. */
static inline bool valid_layout(const Boot *b,U32 size){
    if(size<64 || size>sizeof(Boot) || b->size!=size || b->magic!=MAGIC || (b->version!=1 && b->version!=2) ||
       b->header!=64 || b->stride!=24 || b->flags || b->base!=INFO ||
       !b->count || b->count>MAX_ROWS || b->size!=64+24*b->count+(b->version==2?32:0) ||
       b->top!=TOP || b->entry!=BASE || b->rsdp) return false;
    bool ro=false,copy=false,entry=false,stack=false,info=false,tables=false,free_ram=false,display=false;
    Row aperture={0};
    U64 prev=0;
    for(U32 i=0;i<b->count;i++){
        Row r=b->rows[i];
        if(!r.length || ((r.base|r.length)&(PAGE-1)) || r.flags ||
           r.base<prev || r.base>=LIMIT || r.length>LIMIT-r.base ||
           (!r.base && r.type) || r.type>DISPLAY) return false;
        prev=r.base+r.length;
        switch(r.type){
        case CODE:
            if(entry || r.base!=BASE || prev>INFO) return false;
            entry=true;
            break;
        case RODATA:
            if(ro || r.base<=BASE || prev>INFO) return false;
            ro=true;
            break;
        case FREE:
            if(r.base<END && prev>BASE) return false;
            free_ram=true;
            break;
        case STACK_MEM:
            if(stack || r.base!=STACK || prev!=TOP) return false;
            stack=true;
            break;
        case INFO_MEM:
            if(info || r.base!=INFO || prev!=STACK) return false;
            info=true;
            break;
        case PAGES:
            if(r.base==TABLES && prev==COPY) tables=true;
            break;
        case DATA:
            if(r.base==COPY && prev==END) copy=true;
            break;
        case DISPLAY:
            if(display) return false;
            aperture=r;
            display=true;
            break;
        }
    }
    if(b->version==2){
        Display d=display_info(b);
        if(!display || !display_valid(d) || d.base!=aperture.base ||
           display_span(d)!=aperture.length) return false;
    }
    return entry && ro && stack && info && tables && copy && free_ram;
}
