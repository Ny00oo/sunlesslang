#include <assert.h>
#include <stdio.h>
#include "../native/controls.h"

static Devices d;
static Controls c;
static InputQueue q;

static InputEvent next(void){
    InputEvent e=input_next(&q,&d,400,300);
    interact(&c,&d,e);
    return e;
}
static InputEvent key(Byte b){
    enqueue(&q,b,false,false);
    return next();
}
static InputEvent mouse(Byte s,Byte x,Byte y){
    enqueue(&q,s,true,false);
    enqueue(&q,x,true,false);
    enqueue(&q,y,true,false);
    return next();
}
int main(void){
    q.read=q.write=0xfffffffeu;
    assert(key(KEY_SPACE).kind==DOWN);
    assert(key(KEY_SPACE).kind==NONE && q.write==0);
    key(KEY_TAB); key(KEY_TAB|128);
    assert(c.focus==1 && !c.owner);
    assert(key(KEY_SPACE).kind==NONE);
    key(KEY_SPACE|128);
    assert(!c.selected);
    key(KEY_ENTER); key(KEY_ENTER|128);
    assert(c.selected==1);
    key(42); key(KEY_TAB); key(143); key(170);
    assert(!c.focus);
    key(224); enqueue(&q,8,true,false);
    assert(key(77).key==KEY_RIGHT && c.focus==1);
    key(224); assert(key(205).kind==UP);
    enqueue(&q,200,true,false);
    enqueue(&q,0,true,false);
    assert(next().dx==200);
    key(224); key(42); key(224);
    assert(key(55).key==183 && !d.held[42]);
    key(224); assert(key(183).kind==UP);
    key(224); key(170);
    key(225); key(29); key(69); key(225); key(157);
    assert(key(197).kind==PAUSE);
    key(225); assert(key(4).kind==RESET);
    enqueue(&q,0,true,false);
    assert(mouse(56,255,1).dy==255 && d.x==199);
    assert(mouse(200,20,20).kind==NONE);
    assert(mouse(8,250,255).dx==200 && !d.y);
    assert(mouse(56,0,0).dx==-256 && d.y==256);
    mouse(8,150,0);
    assert(mouse(9,0,0).pressed==1 && c.owner==-1);
    mouse(9,0,100);
    assert(mouse(8,0,0).released==1 && c.selected==1 && !c.owner);
    mouse(10,0,0); assert(!c.focus && !c.selected);
    mouse(12,0,0); assert(c.focus==1);
    mouse(8,0,0);
    key(KEY_SPACE); key(224);
    enqueue(&q,9,true,false); next();
    for(int i=0;i<INPUT_CAP;i++) enqueue(&q,28,false,false);
    assert(!q.lost);
    enqueue(&q,1,false,false);
    assert(next().kind==RESET && !d.prefix && !d.used && !c.owner && !d.held[57]);
    assert(next().kind==NONE && key(KEY_SPACE).kind==DOWN);
    enqueue(&q,0,true,true);
    assert(next().kind==RESET && !c.owner);
    U32 seed=17;
    for(int i=0;i<50000;i++){
        seed=1664525u*seed+1013904223u;
        enqueue(&q,seed>>24,seed&256,false);
        next();
        assert(d.used<3 && d.pause<6 && d.x>=0 && d.x<400 && d.y>=0 && d.y<300);
        assert(c.focus>=0 && c.focus<3 && c.selected>=0 && c.selected<3);
    }
    puts("Native input OK");
}
