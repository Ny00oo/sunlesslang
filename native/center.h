#pragma once
#include "wm.h"
#include "savefs.h"

/* The application catalog lives in the system store, never in My Files. */
enum { AC_X=25, AC_Y=41, AC_W=350, AC_H=218, AC_ROWS=WM_CAP+2, AC_TOP=39 };
enum { AC_IDLE, AC_INSTALL, AC_UPDATE, AC_REMOVE, AC_STOP };
enum { AC_NORMAL, AC_DONE, AC_REJECTED, AC_RESULT, AC_FAILED, AC_NO_SOURCE, AC_DISK };
typedef struct {
    bool open,dirty;
    unsigned row,pending,status,code,bytes[2],incoming;
    U32 result;
    Byte source[PAGE],module[PAGE];
} Center;
typedef unsigned (*CenterVM)(const Byte *,unsigned,bool,U32 *);
static const char *const ac_names[]={"SQUARES.SLB","LOCAL.SLB"};

static inline void center_scan(Center *c,Store store){
    Directory d;
    U32 base;
    c->bytes[0]=c->bytes[1]=0;
    Result r=store.io?mount_store(store,0,1,&d,&base):MEDIA;
    if(r){c->status=AC_DISK;return;}
    for(unsigned i=0;i<d.count;i++) for(unsigned j=0;j<2;j++)
        if(same_name(d.files[i].name,ac_names[j])) c->bytes[j]=d.files[i].size;
}
static inline void center_open(Center *c,Store s){
    c->open=c->dirty=true;
    c->row=c->pending=c->status=c->code=c->result=0;
    center_scan(c,s);
}
static inline void center_event(Center *c,Workspace *w,Store s,InputEvent e,int x,int y,
                                const Byte *demo,unsigned length,CenterVM vm){
    bool click=e.kind==POINTER && (e.pressed&1);
    if(!click && e.kind!=DOWN && e.kind!=RESET) return;
    int k=e.kind==DOWN?e.key:0;
    x-=AC_X;y-=AC_Y;
    c->dirty=true;
    if(click && y>=181 && y<207 && x>=10 && x<340)
        k=x<116?KEY_ENTER:x>=230?(c->pending?KEY_ESC:32):x>=120 && x<226?22:0;
    if(k==KEY_ESC || e.kind==RESET || (click && x>=294 && x<AC_W && y>=0 && y<26)){
        if(!c->pending) c->open=false;
        c->pending=c->status=0;
        return;
    }
    bool enter=k==KEY_ENTER || k==KEY_PAD_ENTER;
    if(c->pending && !enter) return;
    if(!c->pending){
        if(k==0xc8) c->row=(c->row+AC_ROWS-1)%AC_ROWS;
        else if(k==0xd0 || k==KEY_TAB) c->row=(c->row+1)%AC_ROWS;
        else if(click && x>=10 && x<166 && y>=AC_TOP && y<AC_TOP+AC_ROWS*22)
            c->row=(y-AC_TOP)/22;
        else if(!enter && k!=32 && k!=22) return;
        c->status=AC_NORMAL;
    }
    unsigned id=c->row,op=c->pending;
    c->pending=0;
    if(id<WM_CAP){
        Pane *p=w->panes+id;
        if(op==AC_STOP){
            if(p->opened) wm_close(w,id,p->generation);
        }else if(enter){
            if(wm_launch(w,id)>=0) c->open=false;
        }else if(k==32 && p->opened) c->pending=AC_STOP;
        return;
    }
    if(!s.io){c->status=AC_DISK;return;}
    unsigned slot=id-WM_CAP;
    const char *name=ac_names[slot];
    const Byte *src=slot?c->source:demo;
    unsigned size=slot?c->incoming:length;
    bool installed=c->bytes[slot]!=0;
    if(!op){
        if(k==32 && installed) c->pending=AC_REMOVE;
        else if((enter && !installed) || (k==22 && installed)){
            if(!size || size>PAGE) c->status=AC_NO_SOURCE;
            else c->pending=installed?AC_UPDATE:AC_INSTALL;
        }else if(enter){
            U32 n=0;
            Result r=load_file(s,0,1,name,c->module,PAGE,&n);
            if(r){c->status=AC_DISK;return;}
            c->code=vm(c->module,n,false,&c->result);
            c->status=c->code?AC_FAILED:AC_RESULT;
        }
        return;
    }
    Result r;
    if(op==AC_REMOVE) r=change_file(s,0,1,name,NULL,0,REMOVE_FILE);
    else{
        if(!size || size>PAGE){c->status=AC_NO_SOURCE;return;}
        c->code=vm(src,size,true,&c->result);
        if(c->code){c->status=AC_REJECTED;return;}
        r=change_file(s,0,1,name,src,size,op==AC_INSTALL?CREATE_ONLY:REPLACE_FILE);
    }
    c->status=r?AC_DISK:AC_DONE;
    center_scan(c,s);
}
