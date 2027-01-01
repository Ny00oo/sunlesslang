#pragma once
#include "files.h"

static void file_number(FrameSurface s,unsigned value,int x,int y){
    char digits[11]={0};
    unsigned at=10;
    do {digits[--at]='0'+value%10;value/=10;} while(value);
    title(s,digits+at,x-6*(10-at),y,1,6,0xc3cee7);
}
#include "view_panel.h"
static void file_panel(U32 *pixels,const Files *f){
    FrameSurface s={pixels,FM_W,FM_H,FM_W};
    const U32 light=0xe6ecff,mint=0x82eed3,gold=0xffcf99;
    static const char *const modes[]={"","MY FILES","NEW NAME","RENAME TO","COPY TO","DELETE FILE","EDIT TEXT","NEW TEXT","PREVIEW"};
    static const char *const errors[]={"","NOT FOUND","NAME EXISTS","INVALID NAME OR TEXT","LIMIT REACHED","DISK OFFLINE","DISK DAMAGED"};
    box(s,0,0,FM_W,FM_H,0x546989);
    box(s,1,1,FM_W-2,FM_H-2,0x111931);
    box(s,1,1,348,25,0x223555);
    box(s,12,7,8,3,gold);
    box(s,12,10,16,10,gold);
    title(s,modes[f->mode],37,10,1,7,mint);
    title(s,"ESC",294,10,1,6,light);
    title(s,"X",328,10,1,6,gold);
    if(f->mode==FM_VIEW) view_panel(s,f);
    else if(f->mode==FM_LIST){
        title(s,"V VIEW",185,10,1,6,mint);
        title(s,"BYTES",238,10,1,6,light);
        if(!f->dir.count && !f->error) title(s,"EMPTY   PRESS N FOR A NEW FILE",69,92,1,7,light);
        for(unsigned i=0;i<f->dir.count;i++){
            int y=35+16*i;
            bool selected=i==f->row;
            box(s,10,y,330,15,selected?0x304568:0x192442);
            box(s,16,y+4,5,7,selected?mint:0x7584a6);
            title(s,f->dir.files[i].name,30,y+4,1,6,selected?mint:light);
            title(s,view_types[data_type(f->dir.files[i].name)],288,y+4,1,6,gold);
            file_number(s,f->dir.files[i].size,267,y+4);
        }
        if(!f->error){
            file_number(s,f->dir.count,17,170);
            title(s,"OF 8 FILES",22,170,1,6,light);
            file_number(s,f->dir.bytes,199,170);
            title(s,"BYTES USED OF 8 MIB",205,170,1,6,light);
        }
        static const char *const buttons[]={"N NEW","OPEN","R RENAME","C COPY","D DELETE"};
        for(int i=0;i<5;i++){
            box(s,10+i*66,187,63,23,0x253658);
            title(s,buttons[i],17+i*66,195,1,6,i==4?gold:mint);
        }
    }else{
        bool body=f->mode==FM_WRITE || f->mode==FM_EDIT;
        bool del=f->mode==FM_DELETE;
        const char *src=f->mode==FM_WRITE?f->name:f->mode==FM_NEW?"FILE NAME":f->dir.files[f->row].name;
        title(s,src,15,40,1,7,gold);
        if(del) title(s,"DELETE THIS FILE   ENTER TO CONFIRM",15,79,1,7,light);
        else{
            box(s,12,61,326,98,0x091126);
            const char *buf=body?f->text:f->name;
            for(unsigned i=0;i<=f->len;i++){
                int x=20+i%44*7,y=70+i/44*14;
                if(i==f->caret) box(s,x-2,y-1,1,10,mint);
                if(i<f->len) title(s,(char[]){buf[i],0},x,y,1,7,light);
            }
            file_number(s,f->len,41,195);
            title(s,body?"OF 240":"OF 31",47,195,1,6,light);
        }
        box(s,225,187,115,23,del?gold:mint);
        title(s,del?"ENTER DELETE":f->mode==FM_NEW?"ENTER NEXT":"ENTER SAVE",243,195,1,6,0x111931);
    }
    if(f->error) title(s,errors[f->error],14,170,1,7,gold);
    for(unsigned i=0;i<FM_W*FM_H;i++) pixels[i]|=0xff000000u;
}
