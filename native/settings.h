#pragma once
#include "savefs.h"
#include "input.h"

enum { WALL, POINTER_SIZE, POINTER_COLOR, NO_SHADOW, KEY_STEP, STARTUP, PREF_COUNT };
enum { PREF_X=62, PREF_Y=41, PREF_W=276, PREF_H=216, PREF_TOP=33, PREF_ROW=22 };
typedef struct { Byte v[PREF_COUNT]; } Preferences;
typedef struct {
    Preferences current,saved;
    unsigned row;
    bool open,dirty,redraw,invalid;
    Result error;
} Settings;
static inline unsigned pref_choices(unsigned row){
    return row==POINTER_SIZE || row==NO_SHADOW?2:3;
}
static inline bool prefs_valid(Preferences p){
    for(unsigned i=0;i<PREF_COUNT;i++) if(p.v[i]>=pref_choices(i)) return false;
    return true;
}
/* Private SaveFS scope 0/1. This format contains no pointers or compiler padding. */
static inline void settings_load(Settings *p,Store s){
    *p=(Settings){0};
    Byte raw[4+PREF_COUNT];
    U32 size=0;
    Result r=s.io?load_file(s,0,1,"DESKTOP.CFG",raw,sizeof raw,&size):MEDIA;
    if(r==MISSING) return;
    if(r==FULL){p->invalid=true;return;}
    if(r){p->error=r;return;}
    Preferences v;
    if(size!=sizeof raw || raw[0]!='S' || raw[1]!='D' || raw[2]!='P' || raw[3]!=1){
        p->invalid=true;return;
    }
    for(unsigned i=0;i<PREF_COUNT;i++) v.v[i]=raw[4+i];
    if(!prefs_valid(v)){p->invalid=true;return;}
    p->current=p->saved=v;
}
static inline Result settings_save(Settings *p,Store s){
    if(!s.io) return MEDIA;
    if(!prefs_valid(p->current) || p->invalid) return DENIED;
    Byte raw[4+PREF_COUNT]={'S','D','P',1};
    for(unsigned i=0;i<PREF_COUNT;i++) raw[4+i]=p->current.v[i];
    Result r=change_file(s,0,1,"DESKTOP.CFG",raw,sizeof raw,REPLACE_FILE);
    if(r==MISSING) r=change_file(s,0,1,"DESKTOP.CFG",raw,sizeof raw,CREATE_ONLY);
    if(!r) p->saved=p->current;
    return r;
}
static inline void settings_event(Settings *p,Store s,InputEvent e,int x,int y){
    bool click=e.kind==POINTER && (e.pressed&1);
    if(!click && e.kind!=DOWN && e.kind!=RESET) return;
    int k=e.kind==DOWN?e.key:0;
    x-=PREF_X;y-=PREF_Y;
    p->dirty=true;
    if(click && x>=10 && x<PREF_W-10){
        if(y>=PREF_TOP && y<PREF_TOP+PREF_COUNT*PREF_ROW){
            p->row=(y-PREF_TOP)/PREF_ROW;
            k=x<166?KEY_LEFT:KEY_RIGHT;
        }
        if(y>=184 && y<207) k=x<95?19:x<180?KEY_ESC:KEY_ENTER;
    }
    if(k==KEY_ESC || e.kind==RESET){
        p->current=p->saved;
        p->open=false;
        p->redraw=true;
    }else if(k==KEY_ENTER || k==KEY_PAD_ENTER){
        p->error=settings_save(p,s);
        if(!p->error) p->open=false;
    }else if(k==19){
        p->current=(Preferences){0};
        p->redraw=true;
    }else if(k==0xc8) p->row=(p->row+PREF_COUNT-1)%PREF_COUNT;
    else if(k==0xd0 || k==KEY_TAB) p->row=(p->row+1)%PREF_COUNT;
    else if(k==KEY_LEFT || k==KEY_RIGHT || k==KEY_SPACE){
        unsigned n=pref_choices(p->row);
        Byte *v=p->current.v+p->row;
        *v=(*v+(k==KEY_LEFT?n-1:1))%n;
        p->redraw=p->row<KEY_STEP;
    }
}
