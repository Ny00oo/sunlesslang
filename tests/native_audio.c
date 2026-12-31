#include <assert.h>
#include <stdio.h>
#include "../native/timers.h"

static volatile Clock timer;
#define CLOCK (&timer)
static Byte gate=0x30,mode,lo,hi;
static unsigned writes;
static Byte in8(unsigned port){
    assert(port==0x61);
    return gate;
}
#define out8 simulated_write
static void out8(unsigned port,Byte value){
    if(port==0x61) gate=value;
    else if(port==0x43) mode=value;
    else{
        assert(port==0x42);
        if(writes++%2) hi=value;
        else lo=value;
    }
}
#include "../native/speaker.h"

int main(void){
    Byte data[]={'S','F','X','1',32,3,25,0};
    for(unsigned n=0;n<8;n++) assert(!sound_decode(data,n));
    assert(!sound_decode(NULL,8) && !sound_decode(data,9));
    for(unsigned i=0;i<4;i++){
        data[i]^=1;
        assert(!sound_decode(data,8));
        data[i]^=1;
    }
    for(U32 i=0;i<65536;i++){
        assert(sound_valid(i,2)==(i>=120 && i<=3000));
        assert(sound_valid(120,i)==(i>=2 && i<=50));
    }
    U32 cue=sound_decode(data,8);
    assert(cue==(25u<<16)+800 && speaker_start(cue));
    assert(mode==0xb6 && lo+256u*hi==(PIT_HZ+400)/800 && gate==0x33);
    assert(!speaker_start(0) && timer.sound_end==25);
    for(unsigned i=0;i<1000;i++){
        timer.ticks++;
        assert(speaker_start(cue) && timer.sound_end==timer.ticks+25);
        speaker_stop();
        speaker_stop();
        assert(!timer.sound_end && gate==0x30);
    }
    timer.ticks=UINT64_MAX-24;
    assert(!speaker_start(cue) && !timer.sound_end);
    puts("Native speaker bounds, register isolation and restart OK");
}
