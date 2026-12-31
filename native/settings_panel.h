#pragma once
#include "settings.h"

static void settings_panel(U32 *pixels,const Settings *p){
    static const char *const names[]={"WALLPAPER","POINTER SIZE","POINTER COLOR","WINDOW SHADOWS","ARROW STEP","ON STARTUP"};
    static const char *const choices[][3]={
        {"SUNSET","OCEAN","MIDNIGHT"},{"NORMAL","LARGE"},{"WHITE","MINT","GOLD"},
        {"ON","OFF"},{"8 PX","4 PX","16 PX"},{"TWO APPS","EMPTY","ALL APPS"}
    };
    FrameSurface s={pixels,PREF_W,PREF_H,PREF_W};
    U32 mint=0x82eed3,light=0xe6ecff,gold=0xffcf99;
    box(s,0,0,PREF_W,PREF_H,0x546989);
    box(s,1,1,PREF_W-2,PREF_H-2,0x111931);
    box(s,1,1,PREF_W-2,25,0x223555);
    for(int i=0;i<3;i++){
        box(s,12,8+i*5,14,1,mint);
        box(s,14+(i==1?6:1),7+i*5,3,3,mint);
    }
    title(s,"SETTINGS",36,10,1,7,mint);
    title(s,"F9   SYSTEM",192,10,1,6,light);
    for(unsigned i=0;i<PREF_COUNT;i++){
        int y=PREF_TOP+i*PREF_ROW;
        bool active=p->row==i;
        box(s,10,y,256,20,active?0x304568:0x192442);
        if(active) box(s,10,y,3,20,mint);
        title(s,names[i],20,y+7,1,6,active?mint:light);
        title(s,choices[i][p->current.v[i]],183,y+7,1,6,gold);
        for(int j=-3;j<=3;j++){
            int d=j<0?-j:j;
            dot(s,151+d,y+10+j,mint);
            dot(s,254-d,y+10+j,mint);
        }
    }
    title(s,p->invalid?"UNKNOWN FORMAT   READ ONLY":p->error?"DISK ERROR   ESC TO CANCEL":
          p->row==STARTUP?"APPLIES ON NEXT BOOT":"ARROWS CHANGE   ENTER SAVES",
          12,169,1,6,p->invalid||p->error?gold:light);
    for(int i=0;i<3;i++){
        box(s,10+85*i,184,83,23,i==2?mint:0x253658);
        title(s,i==0?"R DEFAULTS":i==1?"ESC CANCEL":"ENTER SAVE",21+85*i,192,1,6,i==2?0x111931:light);
    }
    for(unsigned i=0;i<PREF_W*PREF_H;i++) pixels[i]|=0xff000000u;
}
