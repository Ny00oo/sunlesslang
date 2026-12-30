#include <assert.h>
#include <stdio.h>
#include "../native/bus.h"

static int mode;
static U32 fake(U32 a,unsigned reg){
    if(mode==2) return reg==0?1:reg==12?0x800000:0;
    if(a==0 || a==0x10000){
        if(!reg) return 0xc1b36;
        if(reg==8) return 0x06040000;
        if(reg==24) return 0x10100; /* secondary bus points back to itself */
        return 0;
    }
    if(a==0x10800) return reg==12?0x800000:0;
    if(!mode && a==0x10f00) return reg==0?0xd1b36:reg==8?0xc033000:0;
    return UINT32_MAX;
}
int main(void){
    Inventory inv;
    Pci wanted={0x10f00,0xd1b36,0xc0330};
    enumerate(&inv,fake);
    assert(!inv.truncated && inv.count==4 && present_pci(&inv,wanted));
    mode=1; enumerate(&inv,fake);
    assert(inv.count==3 && !present_pci(&inv,wanted));
    mode=2; enumerate(&inv,fake);
    assert(inv.truncated && inv.count==64);

    Byte dev[]={18,1,0,2,0,0,0,8,39,6,1,0,0,1,1,2,3,1};
    assert(usb_device(dev,18,8) && !usb_device(dev,18,64));
    for(unsigned n=0;n<18;n++) assert(!usb_device(dev,n,8));
    dev[17]=0;
    assert(!usb_device(dev,18,8));
    Byte cfg[256]={9,2,34,0,1,1,6,160,50, 9,4,0,0,1,3,1,2,0,
                   9,33,1,0,0,1,34,52,0, 7,5,129,3,4,0,7};
    assert(usb_hid(cfg,34));
    cfg[16]=1; assert(usb_hid(cfg,34));
    for(unsigned n=0;n<=257;n++) if(n!=34) assert(!usb_hid(cfg,n));
    unsigned indices[]={0,1,2,4,5,7,9,10,13,14,15,16,18,19,23,24,25,27,28,29,30,31,33};
    for(unsigned i=0;i<sizeof indices/sizeof *indices;i++){
        Byte *b=cfg+indices[i],old=*b;
        *b=0; assert(!usb_hid(cfg,34));
        *b=old;
    }
    U32 seed=17;
    for(unsigned i=0;i<50000;i++){
        seed=1664525u*seed+1013904223u;
        unsigned n=9+(seed%248);
        cfg[2]=(Byte)n; cfg[3]=n>>8;
        cfg[9+(seed>>16)%247]=seed>>24;
        bool valid=usb_hid(cfg,n);
        assert(!valid || n==34);
    }
    puts("PCI discovery, removal, bounds and USB descriptors OK");
}
