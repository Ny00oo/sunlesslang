#pragma once
#include "center.h"

static void center_panel(U32 *pixels,const Center *c,const Workspace *w){
    static const char *const names[]={"ORBIT","RIDGE","SWATCH","PULSE","SQUARES","LOCAL SLB"};
    static const char *const info[]={"PLANET VIEW","LANDSCAPE","COLOR PALETTE","SIGNAL VIEW","SUM OF SQUARES","IMPORTED MODULE"};
    static const char *const confirm[]={"","INSTALL MODULE","REPLACE MODULE","REMOVE MODULE","STOP APPLICATION"};
    static const char *const messages[]={"","SAVED","INVALID SLB","RESULT","VM ERROR","USE --APP FILE.SLB","DISK ERROR"};
    FrameSurface s={pixels,AC_W,AC_H,AC_W};
    U32 light=0xe6ecff,mint=0x82eed3,gold=0xffcf99,ink=0x111931;
    box(s,0,0,AC_W,AC_H,0x546989);
    box(s,1,1,AC_W-2,AC_H-2,ink);
    box(s,1,1,348,26,0x223555);
    shell_icon(s,12,8,2,mint);
    title(s,"APPLICATION CENTER",32,10,1,7,mint);
    title(s,"OFFLINE",231,10,1,6,gold);
    title(s,"ESC  X",299,10,1,6,light);
    unsigned id=c->row;
    bool system=id<WM_CAP;
    for(unsigned i=0;i<AC_ROWS;i++){
        int y=AC_TOP+22*i;
        bool active=i==id;
        box(s,10,y,156,20,active?0x304568:0x192442);
        if(active) box(s,10,y,3,20,mint);
        if(i<WM_CAP) shell_icon(s,19,y+5,i,wm_tint[i]);
        else title(s,"SL",18,y+7,1,6,gold);
        title(s,names[i],38,y+7,1,6,active?mint:light);
        bool on=i<WM_CAP?w->panes[i].opened:c->bytes[i-WM_CAP]!=0;
        title(s,i<WM_CAP?(on?(w->panes[i].hidden?"PAUSE":"OPEN"):"READY"):
              (on?"SAVED":"GET"),125,y+7,1,6,on?mint:gold);
    }
    bool installed=!system && c->bytes[id-WM_CAP];
    bool opened=system && w->panes[id].opened;
    bool source=id==WM_CAP || (id==WM_CAP+1 && c->incoming && c->incoming<=PAGE);
    box(s,174,AC_TOP,166,130,0x192442);
    title(s,names[id],184,49,1,8,mint);
    title(s,info[id],184,66,1,6,light);
    title(s,system?"SYSTEM   RING 3":"SLB4   RING 3",184,87,1,6,gold);
    title(s,system?"PRIVATE WINDOW":"NO FILE OR NETWORK IO",184,101,1,6,light);
    if(!system){
        title(s,"SAVED BYTES",184,115,1,6,light);
        file_number(s,c->bytes[id-WM_CAP],329,115);
    }
    if(c->pending){
        title(s,confirm[c->pending],184,135,1,6,gold);
        title(s,"ESC TO CANCEL",184,150,1,6,light);
    }else{
        unsigned status=c->status;
        title(s,status?messages[status]:system?"BUILT IN":source?"SOURCE READY":"USE --APP FILE.SLB",
              184,135,1,6,status>=AC_FAILED?gold:mint);
        if(status==AC_FAILED || status==AC_REJECTED) file_number(s,c->code,328,135);
        if(status==AC_RESULT){
            bool neg=c->result>>31;
            if(neg){
                unsigned digits=1;
                for(U32 value=0u-c->result;value>=10;value/=10) digits++;
                title(s,"-",328-6*(digits+1),150,1,6,light);
            }
            file_number(s,neg?0u-c->result:c->result,328,150);
        }
    }
    if(c->pending){
        box(s,230,181,110,26,0x253658);
        title(s,"ESC CANCEL",255,191,1,6,light);
    }
    box(s,10,181,106,26,mint);
    title(s,c->pending?"ENTER CONFIRM":system?(opened?"ENTER SWITCH":"ENTER OPEN"):
          installed?"ENTER RUN":"ENTER INSTALL",23,191,1,6,ink);
    if(!c->pending && installed && source){
        box(s,120,181,106,26,0x253658);
        title(s,"U UPDATE",146,191,1,6,light);
    }
    if(!c->pending && (installed || opened)){
        box(s,230,181,110,26,0x30263e);
        title(s,system?"D STOP":"D REMOVE",260,191,1,6,gold);
    }
    for(unsigned i=0;i<AC_W*AC_H;i++) pixels[i]|=0xff000000u;
}
