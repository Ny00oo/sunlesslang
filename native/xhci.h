#pragma once
#include "bus.h"

/* q35, QEMU xHCI. Single owner, one outstanding request. No IRQ uses CF8. */
static U32 config(U32 a,unsigned reg){
    U32 v=0x80000000u|a|reg;
    __asm__ volatile("outl %0,%w1"::"a"(v),"d"(0xcf8));
    __asm__ volatile("inl %w1,%0":"=a"(v):"d"(0xcfc));
    return v;
}
static void pci_command(Pci p,unsigned value){
    config(p.address,4);
    __asm__ volatile("outw %w0,%w1"::"a"(value),"d"(0xcfc):"memory");
}

enum { DCBAA=DMA, CMD=DMA+PAGE, EVT=CMD+PAGE, ERST=EVT+PAGE,
       INCTX=ERST+PAGE, OUTCTX=INCTX+PAGE, EP=OUTCTX+PAGE, BUF=EP+PAGE };
typedef struct { U64 data; U32 status,ctrl; } Trb;
typedef struct { unsigned pos,cycle; } Ring;
typedef struct {
    Pci pci;
    volatile U32 *op,*ir,*door;
    Ring commands,events,transfers;
    unsigned slot,port,ports,packet;
    bool active,configured,ejecting;
#ifdef BAD_USB
    bool injected;
#endif
    U32 bridge,slot_reg;
} Host;

static void clear_dma(U64 addr){
    for(unsigned i=0;i<PAGE/8;i++) ((volatile U64 *)addr)[i]=0;
}
static void reg64(volatile U32 *r,U64 v){r[0]=v; r[1]=v>>32;}
static bool wait_reg(volatile U32 *reg,U32 mask,U32 want){
    for(unsigned i=0;i<200000;i++){
        if((*reg&mask)==want) return true;
        __asm__ volatile("pause");
    }
    return false;
}
static void publish(volatile Trb *t,U64 value,U32 size,U32 ctrl){
    t->data=value;
    t->status=size;
    __asm__ volatile("sfence":::"memory");
    t->ctrl=ctrl;
}
static U64 submit(Ring *r,U64 base,U64 data,U32 size,U32 flags){
    volatile Trb *t=(volatile Trb *)base;
    unsigned pos=r->pos++;
    publish(t+pos,data,size,flags|r->cycle);
    if(r->pos==255){
        publish(t+255,base,0,(6<<10)|2|r->cycle);
        r->pos=0;
        r->cycle^=1;
    }
    return (U64)(t+pos);
}
static bool complete(Host *h,U64 ptr,unsigned type){
    Ring *r=&h->events;
    volatile Trb *events=(volatile Trb *)EVT;
    for(unsigned i=0;i<3000000;i++){
        volatile Trb *t=events+r->pos;
        U32 ctrl=t->ctrl;
        if((ctrl&1)!=r->cycle){__asm__ volatile("pause");continue;}
        __asm__ volatile("lfence":::"memory");
        U64 data=t->data;
        U32 code=t->status>>24,kind=(ctrl>>10)&63;
        if(++r->pos==256){r->pos=0; r->cycle^=1;}
        reg64(h->ir+6,((U64)(events+r->pos))|8);
        if(kind==34) continue; /* Port change: read PORTSC on next service. */
        if(kind!=type || code!=1 || data!=ptr) return false;
        if(!h->slot && type==33) h->slot=ctrl>>24;
        return h->slot==1 && (ctrl>>24)==1;
    }
    return false;
}
static bool command(Host *h,unsigned type,U64 data){
    U64 ptr=submit(&h->commands,CMD,data,0,(type<<10)|(h->slot<<24));
    __asm__ volatile("sfence":::"memory");
    h->door[0]=0;
    return complete(h,ptr,33);
}
static bool control(Host *h,U32 setup,unsigned length){
    if(length>256) return false;
    clear_dma(BUF);
    submit(&h->transfers,EP,setup|((U64)length<<48),8,
           (2<<10)|64|(length?(3<<16):0));
    if(length) submit(&h->transfers,EP,BUF,length,(3<<10)|(1<<16));
    U64 end=submit(&h->transfers,EP,0,0,(4<<10)|32|(length?0:(1<<16)));
    __asm__ volatile("sfence":::"memory");
    h->door[h->slot]=1;
    return complete(h,end,32);
}

static bool attach(Host *h,unsigned port){
    volatile U32 *sc=h->op+256+4*(port-1);
    *sc=0x210; /* power and reset */
    if(!wait_reg(sc,19,3)) return false;
    unsigned speed=(*sc>>10)&15;
    if(speed<1 || speed>3) return false;
    h->packet=speed==3?64:8;
    if(!command(h,9,0)) return false;
    clear_dma(INCTX); clear_dma(OUTCTX); clear_dma(EP);
    h->transfers=(Ring){0,1};
    volatile U32 *ctx=(volatile U32 *)INCTX;
    ctx[1]=3;
    ctx[8]=(1<<27)|(speed<<20);
    ctx[9]=port<<16;
    ctx[17]=(h->packet<<16)|(4<<3)|(3<<1);
    ctx[18]=EP|1;
    ctx[20]=8;
    ((volatile U64 *)DCBAA)[1]=OUTCTX;
    if(!command(h,11,INCTX)) return false;
    const Byte *buf=(const Byte *)BUF;
    if(!control(h,0x01000680,18)) return false;
    if(!usb_device(buf,18,h->packet)) goto reject;
    unsigned vid=le16(buf+8),pid=le16(buf+10);
    if(!control(h,0x02000680,9)) return false;
    unsigned size=le16(buf+2);
    if(size<9 || size>256) goto reject;
    if(!control(h,0x02000680,size)) return false;
#ifdef BAD_USB
    if(!h->injected){
        ((volatile Byte *)BUF)[9]=0;
        h->injected=true;
    }
#endif
    if(!usb_hid(buf,size)) goto reject;
    unsigned protocol=buf[16];
    if(!control(h,0x900|(buf[5]<<16),0)) return false;
    h->configured=true;
    logline("USB HID");
    number(vid); number(pid); number(protocol); logline("");
    return true;
reject:
    logline("USB REJECT");
    return true;
}

#define MMIO (SCANOUT+32*1024*1024)
static bool start_host(Host *h,const Boot *boot){
    Pci p=h->pci;
    U32 low=config(p.address,16);
    U64 bar=((U64)config(p.address,20)<<32)|(low&~15u);
    if((low&15)!=4 || !bar || (bar&16383) || bar>LIMIT-16384 ||
       (bar<END && bar+16384>BASE)) return false;
    for(unsigned i=0;i<boot->count;i++){
        Row r=boot->rows[i];
        if(r.type!=RESERVED && bar<r.base+r.length && bar+16384>r.base) return false;
    }
    volatile U64 *pd=(volatile U64 *)(VIDEO_PT+PAGE),*pt=(volatile U64 *)USB_PT;
    for(unsigned i=0;i<4;i++) pt[i]=(bar+i*PAGE)|NOEXEC|0x1b;
    pd[16]=USB_PT|3;
    __asm__ volatile("mov %0,%%cr3"::"r"((U64)ROOT):"memory");
    pci_command(p,0x402);
    volatile U32 *cap=(volatile U32 *)MMIO;
    unsigned len=cap[0]&255,rt=cap[6]&~31u,db=cap[5]&~3u;
    h->ports=cap[1]>>24;
    if(len<32 || len%4 || !h->ports || h->ports>32 || !(cap[1]&255) ||
       (cap[2]&0xffe00000) || (cap[4]&4) || rt<1024 || rt>16320 ||
       db<1024 || db>16376) return false;
    h->op=cap+len/4;
    h->ir=cap+rt/4+8;
    h->door=cap+db/4;
    volatile U32 *op=h->op;
    op[0]=0;
    if(!wait_reg(op+1,1,1)) return false;
    op[0]=2;
    if(!wait_reg(op,2,0) || !wait_reg(op+1,2048,0) || !(op[2]&1)) return false;
    for(U64 a=DMA;a<DISK_BASE;a+=PAGE) clear_dma(a);
    h->commands=h->events=(Ring){0,1};
    ((volatile U64 *)ERST)[0]=EVT;
    ((volatile U64 *)ERST)[1]=256;
    /* Writing ERSTBA immediately fetches the segment table. */
    pci_command(p,0x406);
    op[14]=1;
    reg64(op+12,DCBAA);
    reg64(op+6,CMD|1);
    h->ir[2]=1;
    reg64(h->ir+6,EVT);
    reg64(h->ir+4,ERST);
    op[0]=1;
    return wait_reg(op+1,1,0);
}
static void bus_start(Host *h,const Boot *boot){
    Inventory inv;
    enumerate(&inv,config);
    logline("PCI COUNT"); number(inv.count); logline("");
    if(inv.truncated){logline("PCI LIMIT");return;}
    for(unsigned i=0;i<inv.count;i++){
        Pci p=inv.items[i];
        if(p.id!=0x000d1b36 || p.kind!=0x0c0330) continue;
        h->pci=p;
        /* Dedicated QEMU root port. PCIe slot status follows slot control. */
        for(unsigned j=0;j<inv.count;j++){
            Pci b=inv.items[j];
            if(b.id!=0x000c1b36 || (b.kind>>8)!=0x0604 ||
               (Byte)(config(b.address,24)>>8)!=(p.address>>16)) continue;
            unsigned cap=config(b.address,52)&255;
            for(unsigned k=0;k<48 && cap>=64 && cap<=228 && !(cap&3);k++){
                U32 v=config(b.address,cap);
                if((v&255)==16 && (v&(1<<24))){
                    h->bridge=b.address;
                    h->slot_reg=cap+24;
                    break;
                }
                cap=(v>>8)&255;
            }
        }
        h->active=start_host(h,boot);
        if(!h->active) pci_command(p,0x400);
        logline(h->active?"PCI XHCI":"PCI ERROR");
        return;
    }
    logline("PCI NO XHCI");
}
static void service(Host *h){
    if(config(h->pci.address,0)!=h->pci.id){
        h->active=false;
        h->configured=false;
        logline("PCI REMOVED");
        return;
    }
    if(h->ejecting) return;
    if(h->slot_reg){
        U32 slot=config(h->bridge,h->slot_reg);
        if(slot!=UINT32_MAX && (slot&0x10000) && !(slot&0x400)){
            /* Attention button on this dedicated port. Quiesce before eject. */
            h->op[0]=0;
            if(!wait_reg(h->op+1,1,1)) goto fail;
            pci_command(h->pci,0x400);
            config(h->bridge,h->slot_reg);
            U32 off=(slot&0xfcff)|0x10700;
            __asm__ volatile("outl %0,%w1"::"a"(off),"d"(0xcfc):"memory");
            h->ejecting=true;
            h->configured=false;
            logline("PCI EJECT");
            return;
        }
    }
    for(unsigned i=1;i<=h->ports;i++){
        volatile U32 *sc=h->op+256+4*(i-1);
        U32 s=*sc;
        if(s&0xfe0000) *sc=(s&0xfe0000)|512;
        if(h->port==i && (!(s&1) || (s&(1<<17)))){
            if(h->slot && !command(h,10,0)) goto fail;
            ((volatile U64 *)DCBAA)[1]=0;
            h->configured=false;
            h->slot=h->port=0;
            logline("USB REMOVED");
        }
        if(!h->port && (s&1)){
            h->port=i;
            if(!attach(h,i)) goto fail;
        }
    }
    return;
fail:
    h->op[0]=0;
    pci_command(h->pci,0x400);
    h->active=false;
    h->configured=false;
    logline("USB ERROR");
}
