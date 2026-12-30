#pragma once
#include "boot.h"

/* Translated set 1. Extended physical keys occupy the upper half.
   The IRQ producer never invokes a client or writes to the screen. */
enum { INPUT_CAP=128, KEY_TAB=15, KEY_ENTER=28, KEY_SPACE=57, KEY_ESC=1,
       KEY_LEFT=0xcb, KEY_RIGHT=0xcd, KEY_PAD_ENTER=0x9c, KEY_PAUSE=0xff };
typedef struct { Byte value,aux; } Sample;
typedef struct { Sample queue[INPUT_CAP]; U32 read,write; bool lost; } InputQueue;
typedef struct {
    Byte held[256], prefix, pause, packet[3], used, buttons;
    int x,y;
} Devices;
typedef enum { NONE, DOWN, UP, POINTER, RESET, PAUSE } InputKind;
typedef struct { InputKind kind; int key,dx,dy; Byte pressed,released; } InputEvent;

static inline void enqueue(volatile InputQueue *q,Byte v,bool aux,bool error){
    if(q->lost || error || q->write-q->read>=INPUT_CAP){
        q->lost=true;
        return;
    }
    volatile Sample *p=&q->queue[q->write%INPUT_CAP];
    p->value=v;
    p->aux=aux;
    q->write++;
}

static inline void devices_reset(Devices *d){
    for(unsigned i=0;i<256;i++) d->held[i]=0;
    d->prefix=d->pause=d->used=d->buttons=0;
}

static inline InputEvent key_byte(Devices *d,Byte v){
    if(d->pause){
        static const Byte tail[]={0x1d,0x45,0xe1,0x9d,0xc5};
        if(v!=tail[d->pause-1]){
            devices_reset(d);
            return (InputEvent){.kind=RESET};
        }
        if(++d->pause==6){
            d->pause=0;
            return (InputEvent){.kind=PAUSE,.key=KEY_PAUSE};
        }
        return (InputEvent){0};
    }
    if(v==0xe1){d->prefix=0; d->pause=1; return (InputEvent){0};}
    if(v==0xe0){d->prefix=128;return (InputEvent){0};}
    if(!v || v==255){
        devices_reset(d);
        return (InputEvent){.kind=RESET};
    }
    unsigned k=(v&127)|d->prefix;
    d->prefix=0;
    if(k==0xaa || k==0xb6) return (InputEvent){0}; /* Print Screen fake shift */
    bool down=!(v&128);
    if(d->held[k]==down) return (InputEvent){0};
    d->held[k]=down;
    return (InputEvent){.kind=down?DOWN:UP,.key=(int)k};
}

static inline int constrain(int x,int limit){
    return x<0?0:x>=limit?limit-1:x;
}
static inline InputEvent mouse_byte(Devices *d,Byte v,int width,int height){
    if(!d->used && !(v&8)) return (InputEvent){0};
    d->packet[d->used++]=v;
    if(d->used<3) return (InputEvent){0};
    d->used=0;
    Byte status=d->packet[0], buttons=status&7;
    int dx=(status&64)?0:(int)d->packet[1]-((status&16)?256:0);
    int dy=(status&128)?0:((status&32)?256:0)-(int)d->packet[2];
    int x=constrain(d->x+dx,width),y=constrain(d->y+dy,height);
    InputEvent ev={.kind=POINTER,.dx=x-d->x,.dy=y-d->y,
                   .pressed=buttons&~d->buttons,.released=d->buttons&~buttons};
    d->x=x;
    d->y=y;
    d->buttons=buttons;
    if(!ev.dx && !ev.dy && !ev.pressed && !ev.released) ev.kind=NONE;
    return ev;
}

/* Called with local IRQs masked. Lost bytes invalidate prefixes and holds.
   Never replay a partial click after an overflow. */
static inline InputEvent input_next(volatile InputQueue *q,Devices *d,int width,int height){
    if(q->lost){
        q->read=q->write;
        q->lost=false;
        devices_reset(d);
        return (InputEvent){.kind=RESET};
    }
    while(q->read!=q->write){
        Sample s=q->queue[q->read%INPUT_CAP];
        q->read++;
        InputEvent e=s.aux?mouse_byte(d,s.value,width,height):key_byte(d,s.value);
        if(e.kind!=NONE) return e;
    }
    return (InputEvent){0};
}
