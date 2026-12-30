#pragma once
#include "frames.h"
#include "irq.h"

/* One supervisor-only PML4 slot. No arbitrary physical aliases or executable
   heap pages. The calling CPU owns the window with interrupts disabled. */
#define HEAP (1ULL<<40)
#define SLOT_SIZE (1ULL<<39)
#define ADDRESS 0x000ffffffffff000ULL
#define NOEXEC (1ULL<<63)
enum { PRESENT=1, WRITE=2 };

static inline bool heap_address(U64 va){
    return !(va%PAGE) && va>=HEAP && va<HEAP+SLOT_SIZE;
}

#ifndef HOST_MEMORY_TEST
static inline void flush(U64 va){
    __asm__ volatile("invlpg (%0)"::"r"(va):"memory");
}
static inline volatile U64 *window(U64 frame){
    ((volatile U64 *)LEAVES)[511]=frame?(frame|PRESENT|WRITE|NOEXEC):0;
    flush(WINDOW);
    return (volatile U64 *)WINDOW;
}

/* Construct an independent hierarchy before removing the firmware jump
   page and bootstrap aliases. Keep all old frames off the free list. */
static inline void install_root(const Boot *b){
    volatile U64 *root=(volatile U64 *)ROOT;
    volatile U64 *pt=(volatile U64 *)LEAVES;
    for(unsigned i=0;i<4*512;i++) root[i]=0;
    root[0]=(ROOT+PAGE)|3;
    root[512]=(ROOT+2*PAGE)|3;
    root[1024+BASE/(512*PAGE)]=LEAVES|3;
    for(U32 i=0;i<b->count;i++){
        Row r=b->rows[i];
        if(r.type==CODE || r.type==RODATA){
            for(U64 a=r.base;a<r.base+r.length;a+=PAGE)
                pt[(a-BASE)/PAGE]=a|PRESENT|(r.type==CODE?0:NOEXEC);
        }
    }
    for(U64 a=STACK;a<END;a+=PAGE){
        if(a>=TABLES && a<ROOT) continue;
        pt[(a-BASE)/PAGE]=a|PRESENT|NOEXEC|(a>=COPY && a<STATE?0:WRITE);
    }
    __asm__ volatile("mov %0,%%cr3"::"r"((U64)ROOT):"memory");
}
#endif

/* A walk holds only physical addresses. Window pointers expire on remap. */
typedef struct { U64 table[4]; unsigned index[4]; U64 leaf; } Walk;
static inline int walk(U64 va,Walk *path){
    path->table[0]=ROOT;
    for(int i=0;i<4;i++){
        unsigned index=(va>>(39-9*i))&511;
        path->index[i]=index;
        U64 e=window(path->table[i])[index];
        window(0);
        if(!(e&PRESENT)) return i;
        if(i==3) path->leaf=e;
        else path->table[i+1]=e&ADDRESS;
    }
    return 4;
}

static inline void set_entry(Walk *p,int level,U64 e){
    window(p->table[level])[p->index[level]]=e;
    window(0);
}

static inline U64 page_create_locked(Frames *f,U64 va,bool writable){
    if(!heap_address(va)) return 0;
    Walk p;
    int first=walk(va,&p);
    if(first==4) return 0;
    U64 fresh[4];
    /* Acquire and clear every missing page before publishing the branch. */
    for(int i=first;i<4;i++){
        fresh[i]=frame_take(f);
        if(!fresh[i]){
            while(i>first) frame_release(f,fresh[--i]);
            return 0;
        }
        volatile U64 *page=window(fresh[i]);
        for(unsigned j=0;j<512;j++) page[j]=0;
        window(0);
        if(i<3){
            p.table[i+1]=fresh[i];
            p.index[i+1]=(va>>(30-9*i))&511;
        }
    }
    set_entry(&p,3,fresh[3]|PRESENT|NOEXEC|(writable?WRITE:0));
    for(int i=2;i>=first;i--) set_entry(&p,i,fresh[i]|PRESENT|WRITE);
    flush(va);
    return fresh[3];
}

static inline U64 page_lookup_locked(U64 va){
    Walk p;
    return heap_address(va) && walk(va,&p)==4?p.leaf:0;
}

static inline bool page_protect_locked(U64 va,bool writable){
    Walk p;
    if(!heap_address(va) || walk(va,&p)!=4) return false;
    set_entry(&p,3,(p.leaf&ADDRESS)|PRESENT|NOEXEC|(writable?WRITE:0));
    flush(va);
    return true;
}

static inline bool page_destroy_locked(Frames *f,U64 va){
    Walk p;
    if(!heap_address(va) || walk(va,&p)!=4) return false;
    U64 frame=p.leaf&ADDRESS;
    for(int i=3;i>=0;i--){
        set_entry(&p,i,0);
        flush(va);
        if(!frame_release(f,frame)) return false;
        if(!i) break;
        frame=p.table[i];
        volatile U64 *table=window(frame);
        unsigned j=0;
        while(j<512 && !(table[j]&PRESENT)) j++;
        window(0);
        if(j!=512) break;
    }
    return true;
}

static inline U64 page_create(Frames *f,U64 va,bool writable){
    U64 flags=irq_save();
    U64 result=page_create_locked(f,va,writable);
    irq_restore(flags);
    return result;
}

static inline U64 page_lookup(U64 va){
    U64 flags=irq_save();
    U64 result=page_lookup_locked(va);
    irq_restore(flags);
    return result;
}

static inline bool page_protect(U64 va,bool writable){
    U64 flags=irq_save();
    bool result=page_protect_locked(va,writable);
    irq_restore(flags);
    return result;
}

static inline bool page_destroy(Frames *f,U64 va){
    U64 flags=irq_save();
    bool result=page_destroy_locked(f,va);
    irq_restore(flags);
    return result;
}
