#pragma once
#include "savefs.h"

/* Dedicated QEMU transitional virtio-blk, legacy I/O BAR, one split queue.
   One request in flight. DMA storage remains reserved even after timeout. */
enum { VQ=DISK_BASE, REQ=VQ+3*PAGE, SAVE_PCI=9<<11 };
typedef struct { U64 address; U32 size; uint16_t flags,next; } Descriptor;
typedef struct { unsigned port,count; uint16_t index; bool online; } Disk;
static U32 disk_read32(unsigned port){
    U32 v;
    __asm__ volatile("inl %w1,%0":"=a"(v):"d"(port));
    return v;
}
static unsigned disk_read16(unsigned port){
    uint16_t v;
    __asm__ volatile("inw %w1,%0":"=a"(v):"d"(port));
    return v;
}
static void disk_write32(unsigned port,U32 v){
    __asm__ volatile("outl %0,%w1"::"a"(v),"d"(port):"memory");
}
static void disk_write16(unsigned port,unsigned v){
    __asm__ volatile("outw %w0,%w1"::"a"(v),"d"(port):"memory");
}
static void disk_stop(Disk *d){
    d->online=false;
    out8(d->port+18,0);
    pci_command((Pci){.address=SAVE_PCI},0x400);
}
static bool transfer(void *ctx,unsigned op,U32 sector,Byte *bytes){
    Disk *d=ctx;
    if(!d->online || sector>=VOLUME || (op==WRITE_BLOCK && !sector) || op>SYNC_BLOCK)
        return false;
    volatile Descriptor *desc=(volatile Descriptor *)VQ;
    volatile uint16_t *avail=(volatile uint16_t *)(desc+d->count);
    volatile uint16_t *used=(volatile uint16_t *)(((U64)(avail+3+d->count)+PAGE-1)&~4095ULL);
    volatile U32 *request=(volatile U32 *)REQ;
    volatile Byte *data=(volatile Byte *)(REQ+16),*status=data+SECTOR;
    request[0]=op==SYNC_BLOCK?4:op;
    request[1]=0; request[2]=sector; request[3]=0;
    *status=255;
    if(op==WRITE_BLOCK) for(unsigned i=0;i<SECTOR;i++) data[i]=bytes[i];
    desc[0]=(Descriptor){REQ,16,1,op==SYNC_BLOCK?2:1};
    desc[1]=(Descriptor){REQ+16,SECTOR,op==READ_BLOCK?3:1,2};
    desc[2]=(Descriptor){REQ+16+SECTOR,1,2,0};
    avail[0]=1;
    avail[2+d->index%d->count]=0;
    __asm__ volatile("mfence":::"memory");
    avail[1]=++d->index;
    __asm__ volatile("mfence":::"memory");
    disk_write16(d->port+16,0);
    for(unsigned n=0;n<4000000;n++){
        if(used[1]!=d->index){__asm__ volatile("pause");continue;}
        __asm__ volatile("lfence":::"memory");
        volatile U32 *completed=(volatile U32 *)(used+2)+2*((uint16_t)(d->index-1)%d->count);
        if(*status || completed[0] || completed[1]!=(op==READ_BLOCK?513u:1u)) break;
        if(op==READ_BLOCK) for(unsigned i=0;i<SECTOR;i++) bytes[i]=data[i];
        return true;
    }
    disk_stop(d);
    return false;
}
static bool disk_start(Disk *d){
    if(config(SAVE_PCI,0)!=0x10011af4 || config(SAVE_PCI,44)>>16!=2) return false;
    U32 bar=config(SAVE_PCI,16);
    if(!(bar&1) || bar<0x1000 || bar>0xffe1) return false;
    unsigned p=d->port=bar&~3u;
    pci_command((Pci){.address=SAVE_PCI},0x401);
    out8(p+18,0);
    if(in8(p+18)) goto fail;
    out8(p+18,1); out8(p+18,3);
    U32 features=disk_read32(p);
    if((features&32) || !(features&512) || disk_read32(p+20)!=VOLUME || disk_read32(p+24)) goto fail;
    disk_write32(p+4,512); /* FLUSH */
    disk_write16(p+14,0);
    d->count=disk_read16(p+12);
    if(d->count<4 || d->count>256 || (d->count&(d->count-1)) || disk_read32(p+8)) goto fail;
    for(U64 a=VQ;a<REQ+PAGE;a+=PAGE) clear_dma(a);
    pci_command((Pci){.address=SAVE_PCI},0x405);
    disk_write32(p+8,VQ/PAGE);
    out8(p+18,7);
    d->online=true;
    Byte label[SECTOR];
    const char *tag="SUNLESS-SAVE-V1";
    if(!transfer(d,READ_BLOCK,0,label)) return false;
    for(unsigned i=0;i<16;i++) if(label[i]!=tag[i]) goto fail;
    return true;
fail:
    disk_stop(d);
    return false;
}

#ifdef TEST_SAVE
/* Disposable image only. Exercise a second namespace on the real I/O path. */
static void verify_storage(Disk *disk){
    Store a={transfer,disk,1,1},b={transfer,disk,0,1};
    Byte source[1051],copy[1051];
    U32 size;
    for(unsigned i=0;i<sizeof source;i++) source[i]=(Byte)(i*13);
    require_memory(change_file(a,0,1,"slot",source,1,CREATE_ONLY)==DENIED);
    require_memory(change_file(a,1,1,"../slot",source,1,CREATE_ONLY)==DENIED);
    require_memory(change_file(a,1,1,"slot",source,sizeof source,CREATE_ONLY)==SAVE_OK);
    require_memory(change_file(a,1,1,"slot",source,1,CREATE_ONLY)==EXISTS);
    require_memory(change_file(a,1,1,"item",source,QUOTA+1,CREATE_ONLY)==FULL);
    require_memory(change_file(a,1,1,"item",source,QUOTA,CREATE_ONLY)==FULL);
    require_memory(load_file(b,0,1,"slot",copy,sizeof copy,&size)==MISSING);
    require_memory(change_file(a,1,1,"item",source,sizeof source,CREATE_ONLY)==SAVE_OK);
    require_memory(change_file(a,1,1,"slot",source,17,REPLACE_FILE)==SAVE_OK);
    require_memory(change_file(a,1,1,"slot",NULL,0,REMOVE_FILE)==SAVE_OK);
    require_memory(load_file(a,1,1,"item",copy,sizeof copy,&size)==SAVE_OK);
    require_memory(size==sizeof source);
    for(unsigned i=0;i<size;i++) require_memory(copy[i]==source[i]);
    logline("STORE VERIFIED");
}
#endif
