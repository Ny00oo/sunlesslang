#pragma once
#include "input.h"

typedef struct {
    int storage;
    U32 vm_result;
    int focus,selected,owner; /* positive physical key or -1 for mouse capture */
} Controls;
static inline int hit(int x,int y){
    if(y>=248 && y<272)
        for(int i=0;i<3;i++) if(x>=62+95*i && x<148+95*i) return i;
    return -1;
}
static inline void focus(Controls *c,int next){
    /* A release belongs only to the control that received the press.
       Keep the physical bitmap so typematic cannot rearm a held key. */
    c->owner=0;
    c->focus=next;
}
static inline void interact(Controls *c,const Devices *d,InputEvent e){
    int target=hit(d->x,d->y);
    if(e.kind==RESET) c->owner=0;
    if(e.kind==DOWN){
        switch(e.key){
        case KEY_TAB:
            focus(c,(c->focus+((d->held[42]||d->held[54])?2:1))%3);
            break;
        case KEY_LEFT: focus(c,(c->focus+2)%3); break;
        case KEY_RIGHT: focus(c,(c->focus+1)%3); break;
        case KEY_ESC: focus(c,c->selected=0); break;
        case KEY_SPACE: case KEY_ENTER: case KEY_PAD_ENTER:
            if(!c->owner) c->owner=e.key;
            break;
        }
    }
    if(e.kind==UP && c->owner==e.key){
        c->selected=c->focus;
        c->owner=0;
    }
    if(e.kind==POINTER){
        if(e.pressed&2){ focus(c,c->selected=0); return; }
        if(e.pressed&4){ focus(c,(c->focus+1)%3); return; }
        if(e.pressed&1){
            focus(c,target<0?c->selected:target);
            if(target>=0) c->owner=-1;
        }
        if((e.released&1) && c->owner==-1){
            if(target==c->focus) c->selected=target;
            c->owner=0;
        }
    }
}
