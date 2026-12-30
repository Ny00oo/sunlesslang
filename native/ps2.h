#pragma once
#include "input.h"
#define INPUT_QUEUE ((volatile InputQueue *)INPUT_BASE)
_Static_assert(sizeof(InputQueue)<=PAGE,"input queue");

static bool ps2_write(uint16_t port,Byte value){
    for(unsigned n=0;n<20000;n++){
        if(!(in8(0x64)&2)){
            out8(port,value);
            return true;
        }
    }
    return false;
}
static bool ps2_send(bool mouse,Byte command){
    for(unsigned attempt=0;attempt<3;attempt++){
        if(mouse && !ps2_write(0x64,0xd4)) return false;
        if(!ps2_write(0x60,command)) return false;
        for(unsigned n=0;n<20000;n++){
            Byte status=in8(0x64);
            if(!(status&1)) continue;
            Byte v=in8(0x60);
            if(status&0xc0) return false;
            if(!!(status&32)!=mouse) continue;
            if(v==0xfa) return true;
            if(v==0xfe) break;
        }
    }
    return false;
}
static inline bool ps2_start(void){
    /* OVMF q35 i8042, both PICs masked. Reestablish the wire protocols
       regardless of which devices the firmware used. */
    if(!ps2_write(0x64,0xad) || !ps2_write(0x64,0xa7)) return false;
    for(unsigned i=0;i<64 && (in8(0x64)&1);i++) (void)in8(0x60);
    if(in8(0x64)&1) return false;
    if(!ps2_write(0x64,0x60) || !ps2_write(0x60,0x04) ||
       !ps2_write(0x64,0xae) || !ps2_write(0x64,0xa8)) return false;
    if(!ps2_send(false,0xf5) || !ps2_send(true,0xf5) ||
       !ps2_send(false,0xf0) || !ps2_send(false,2) ||
       !ps2_send(true,0xf6) || !ps2_send(false,0xf4) || !ps2_send(true,0xf4))
        return false;
    /* Translate set 2 to set 1, IRQ1 and IRQ12, no polling in the main loop. */
    if(!ps2_write(0x64,0x60) || !ps2_write(0x60,0x47)) return false;
    out8(0xa1,0xef);
    out8(0x21,0xf9); /* keyboard and slave cascade */
    return true;
}
static void ps2_irq(void){
    for(unsigned i=0;i<16;i++){
        Byte status=in8(0x64);
        if(!(status&1)) break;
        enqueue(INPUT_QUEUE,in8(0x60),status&32,status&0xc0);
    }
}
