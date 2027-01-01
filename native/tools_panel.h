#pragma once
#include "utilities.h"

static void calc_text(const Calculator *c,char *dst){
    unsigned v=c->value<0?-c->value:c->value;
    if(c->value<0 || c->negative) *dst++='-';
    for(unsigned d=100000000;d;d/=10){
        if(d>1000 && d>v) continue;
        if(d==100 && (v%1000 || c->places)) *dst++='.';
        if(d<1000 && !(v%(10*d)) && c->places<(d==100?2:d==10?3:4)) break;
        *dst++='0'+v/d%10;
    }
    *dst=0;
}
static void tools_panel(U32 *pixels,const Utilities *u){
    static const char *const names[]={"NOTES","CALCULATOR","PAINT"};
    static const char *const labels[]={"7","8","9","DIV","4","5","6","MUL","1","2","3","SUB","0",".","OK","ADD","CLEAR","SIGN"};
    FrameSurface s={pixels,FM_W,FM_H,FM_W};
    U32 fg=0xe6ecff,ink=0x111931,card=0x263957,mint=0x82eed3,gold=0xffcf99;
    unsigned t=u->tab;
    box(s,0,0,350,218,0x546989);
    box(s,1,1,348,216,ink);
    for(unsigned i=0;i<3;i++){
        box(s,5+100*i,4,98,22,t==i?mint:card);
        title(s,names[i],14+100*i,11,1,7,t==i?ink:fg);
        if(u->changed[i]) box(s,93+100*i,12,4,4,0xe96564);
    }
    title(s,"X",327,11,1,6,fg);
    if(u->confirm){
        title(s,"DISCARD ALL UNSAVED CHANGES",73,72,1,8,gold);
        box(s,20,95,156,30,card);box(s,180,95,150,30,mint);
        title(s,"Y  DISCARD",60,106,1,7,fg);title(s,"ESC  BACK",221,106,1,7,ink);
    }else if(u->status[t] && !u->changed[t]){
        title(s,"CANNOT OPEN FILE",64,84,2,14,gold);
        title(s,"CHECK FORMAT OR DISK IN F8",82,122,1,7,fg);
    }else{
        if(t==NOTES){
            title(s,"NOTES.TXT",16,36,1,7,gold);
            title(s,"44 X 10",276,36,1,7,fg);
            box(s,12,49,326,130,0xf5ebdf);
            unsigned pos=0;
            for(unsigned i=0;i<=u->len;i++){
                int x=20+pos%44*7,y=54+pos/44*12;
                if(i==u->caret) box(s,x-2,y,2,10,0xc44a38);
                char ch=u->note[i],str[]={ch,0};
                if(ch && ch!='\n') title(s,str,x,y+1,1,7,ink);
                pos=ch=='\n'?(pos/44+1)*44:pos+1;
            }
        }else if(t==CALCULATOR){
            char str[14];calc_text(&u->calc,str);
            char op=u->calc.op;
            title(s,op=='+'?"ADD":op=='-'?"SUB":op=='*'?"MUL":op=='/'?"DIV":"",20,46,1,7,gold);
            title(s,u->calc.error==1?"ZERO DIVISOR":u->calc.error?"OVERFLOW":str,102,40,2,15,mint);
            for(unsigned i=0;i<18;i++){
                int x=i<16?15+i%4*64:271,y=i<16?70+i/4*28:70+(i-16)*56;
                box(s,x,y,61,i<16?25:53,i==14?mint:card);
                title(s,labels[i],x+(i>=16?12:i%4==3?20:25),y+(i>=16?23:9),1,7,
                      i==14?ink:i%4==3 || i>=16?gold:fg);
            }
            title(s,"ENTER  OK     C  CLEAR     N  SIGN",20,196,1,8,fg);
        }else{
            for(unsigned i=0;i<CELLS;i++){
                const Byte *p=u->art+28+i*4;
                int x=12+i%32*8,y=36+i/32*8;
                box(s,x,y,8,8,(p[0]<<16)|(p[1]<<8)|p[2]);
                if(i==u->y*32+u->x){box(s,x,y,8,1,fg);box(s,x,y,1,8,fg);}
            }
            for(unsigned i=0;i<8;i++){
                int x=278+i%2*32,y=36+i/2*36;
                box(s,x,y,30,33,u->ink==i?gold:card);
                box(s,x+3,y+3,24,27,inks[i]);
            }
        }
        if(t!=CALCULATOR){
            title(s,u->status[t]?"SAVE FAILED - RETRY":t==NOTES?"TAB  SWITCH     ESC  CLOSE":"1-8  COLOR    U  UNDO",14,197,1,7,gold);
            box(s,245,188,95,25,u->changed[t]?mint:card);
            title(s,u->changed[t]?"F12  SAVE":"READY",261,197,1,7,u->changed[t]?ink:fg);
        }
    }
    for(unsigned i=0;i<FM_W*FM_H;i++) pixels[i]|=0xff000000u;
}
