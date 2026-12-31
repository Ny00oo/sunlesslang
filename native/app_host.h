#pragma once
#include "apps.h"

/* Stable supervisor aliases. Each guest sees only its own buffer at USER_WORK. */
static U32 *app_buffer(unsigned id){
    return (U32 *)(HEAP+0x400000+id*0x80000);
}
static AppFrame *app_frame(unsigned id){
    return (AppFrame *)(arena(id+1)+8*PAGE);
}
static void app_drop(AppState *a,unsigned id,unsigned pages){
    RUN->tasks[id+1].state=DEAD;
    reap(id+1);
    while(pages){
        U64 va=(U64)app_buffer(id)+(--pages)*PAGE;
        volatile U64 *p=(volatile U64 *)va;
        for(unsigned j=0;j<PAGE/8;j++) p[j]=0;
        require_memory(page_destroy((Frames *)STATE,va));
    }
    *a=(AppState){0};
}
static bool app_start(AppState *a,unsigned id,U32 generation,const Byte *start,const Byte *end){
    unsigned slot=id+1;
    if(RUN->tasks[slot].state!=UNUSED) return false;
    spawn(slot,start,end,APP_BUDGET);
    U64 *pt=(U64 *)(arena(slot)+3*PAGE);
    for(unsigned j=0;j<APP_PAGES;j++){
        U64 pa=page_create((Frames *)STATE,(U64)app_buffer(id)+j*PAGE,true);
        if(!pa){app_drop(a,id,j);return false;}
        pt[8+j]=pa|7|NOEXEC;
    }
    RUN->tasks[slot].cpu.si=4;
    a->generation=generation;
    return true;
}

/* Run one bounded round. Idle clients keep their registers and private mappings.
   Slot zero belongs to the window manager and is unused during this round. */
static bool app_round(AppState *apps,Workspace *w){
    U64 flags=irq_save();
    unsigned failures=0;
    for(unsigned id=0;id<WM_CAP;id++){
        AppState *a=apps+id;
        Pane *p=w->panes+id;
        Task *t=RUN->tasks+id+1;
        if(a->generation && (!p->opened || a->generation!=p->generation))
            app_drop(a,id,APP_PAGES);
        if(!p->opened || p->hidden) continue;
        if(!a->generation && !app_start(a,id,p->generation,vm_code,vm_code+sizeof vm_code)){
            failures|=1u<<id;
            continue;
        }
        *app_frame(id)=app_request(a,p,id,token(t,id+1));
        t->budget=APP_BUDGET;
        t->deadline=CLOCK->ticks+50;
        ready(t,CLOCK->ticks);
    }
    out8(0x21,0xfe);
    for(;;){
        int slot=pick(RUN,CLOCK->ticks);
        if(slot<0) break;
        dispatch_task(slot);
        Task *t=RUN->tasks+slot;
        Context *r=&t->cpu;
        if(r->vector>=32 && r->vector<48) continue;
        unsigned id=slot-1;
        if(t->state==READY && r->vector==128 && r->bx==YIELD_TASK && !r->ax &&
           app_accept(apps+id,app_frame(id),w->panes+id,id,t)){
            t->state=BLOCKED;
            t->deadline=UINT64_MAX;
            t->budget=1;
        }else t->state=DEAD;
    }
    out8(0x21,0xf8);
    for(unsigned id=0;id<WM_CAP;id++){
        if(RUN->tasks[id+1].state==DEAD){
            Task *t=RUN->tasks+id+1;
            logline("APP FAULT");
            number(id);number(t->cpu.vector);number(t->cpu.error);number(t->budget);logline("");
            app_drop(apps+id,id,APP_PAGES);
            failures|=1u<<id;
        }
        if(failures&(1u<<id)){
            /* A background failure must not undo the foreground resize. */
            if(wm_active(w)!=(int)id && w->grab) w->grab=WM_IDLE;
            wm_close(w,id,w->panes[id].generation);
            logline("APP STOP");
        }
    }
    irq_restore(flags);
    return failures==0;
}

/* Exercise both failure paths alongside real clients before enabling input. */
static void app_probe(void){
    AppState a[WM_CAP]={0};
    Workspace w={0};
    unsigned free_before=((Frames *)STATE)->available;
    for(int id=0;id<WM_CAP;id++) wm_open(&w);
    task_check(app_start(a+2,2,1,bad_kernel,bad_kernel_end));
    RUN->tasks[3].cpu.r8=arena(1)+8*PAGE;
    task_check(app_start(a+3,3,1,spinner,spinner_end));
    RUN->tasks[4].cpu.si=USER_DATA;
    task_check(!app_round(a,&w) && w.count==2 && a[0].sequence==1 && a[1].sequence==1);
    U64 first=token(RUN->tasks+3,3);
    w.panes[0].hidden=1;
    task_check(app_round(a,&w) && a[0].sequence==1 && a[1].sequence==2);
    w.panes[0].hidden=0;
    wm_open(&w);
    task_check(app_round(a,&w) && a[0].sequence==2 && a[1].sequence==3 &&
               a[2].sequence==1 && token(RUN->tasks+3,3)!=first);
    while(w.count){
        int id=w.order[w.count-1];
        wm_close(&w,id,w.panes[id].generation);
    }
    task_check(app_round(a,&w) && !RUN->pages && free_before==((Frames *)STATE)->available);
    logline("SUNLESS:APPS-ISOLATED");
}
