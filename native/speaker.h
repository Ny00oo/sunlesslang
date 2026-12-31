#pragma once
#include "audio.h"

/* Single CPU, caller holds IRQ exclusion. PIT channel 0 remains the clock. */
static void speaker_stop(void){
    if(CLOCK->sound_end) out8(0x61,in8(0x61)&~3u);
    CLOCK->sound_end=0;
}
static bool speaker_start(U32 cue){
    U32 hz=cue&65535,ticks=cue>>16;
    if(!sound_valid(hz,ticks) || CLOCK->ticks>UINT64_MAX-ticks) return false;
    speaker_stop();
    U32 divisor=(PIT_HZ+hz/2)/hz;
    out8(0x43,0xb6);
    out8(0x42,(Byte)divisor);
    out8(0x42,(Byte)(divisor>>8));
    CLOCK->sound_end=CLOCK->ticks+ticks;
    out8(0x61,in8(0x61)|3);
    return true;
}
