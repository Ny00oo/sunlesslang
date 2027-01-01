#pragma once
#include "wm.h"

_Static_assert(W==WM_WIDTH && H==300,"desktop dimensions");
/* One isolated transition. Only checked data is copied back from Ring 3. */
static bool desktop_event(Workspace *w,InputEvent e,const Devices *dev,int step){
    U64 flags=irq_save();
    spawn(0,vm_code,vm_code+sizeof vm_code,32);
    Task *t=RUN->tasks;
    WMRequest *q=(WMRequest *)(arena(0)+8*PAGE);
    *q=(WMRequest){*w,e,dev->x,dev->y,dev->held[42]||dev->held[54],dev->held[56]||dev->held[184],step};
    t->cpu.si=3;
    run_user(RUN,t);
    bool ok=t->cpu.vector==128 && t->cpu.ax==ABI && t->cpu.bx==EXIT_TASK &&
            !t->cpu.dx && wm_valid(&q->state);
    if(ok) *w=q->state;
    reap(0);
    out8(0x21,0xf8);
    irq_restore(flags);
    return ok;
}

/* Slot zero is idle between WM requests. Give the verifier and runner a
   fresh address space, one read-only module page and seven NX scratch pages. */
static unsigned center_vm(const Byte *bytes,unsigned n,bool verify,U32 *result){
    if(!n || n>PAGE) return 1;
    U64 flags=irq_save();
    spawn(0,vm_code,vm_code+sizeof vm_code,64);
    U64 a=arena(0);
    U64 *pt=(U64 *)(a+3*PAGE);
    for(unsigned j=0;j<n;j++) ((Byte *)(a+10*PAGE))[j]=bytes[j];
    for(unsigned j=0;j<8;j++) pt[8+j]=(a+(10+j)*PAGE)|NOEXEC|(j?7:5);
    Task *t=RUN->tasks;
    t->cpu.di=n;
    t->cpu.si=verify?5:0;
    run_user(RUN,t);
    bool ok=t->cpu.vector==128 && t->cpu.ax==ABI && t->cpu.bx==EXIT_TASK;
    unsigned status=ok?(U32)t->cpu.dx:10;
    *result=status?0:(U32)t->cpu.cx;
    reap(0);
    out8(0x21,0xf8);
    irq_restore(flags);
    return status;
}

#include "app_host.h"
#include "desktop_layers.h"

#define DESK_MEMORY ((DeskMemory *)(HEAP+0x100000))
static void desktop_draw(Hal *h,const Workspace *w){
    PaintStats stats={0};
    require_memory(desktop_paint(DESK_MEMORY,w,h->devices.x,h->devices.y,h->surface.pixels,
                                 h->display,h->output,&stats));
    Files *f=&DESK_MEMORY->files;
    if(f->mode){
        logline("FILES");
        number(f->mode);number(f->dir.count);number(f->row);number(f->dir.bytes);
        number(f->len);number(f->error);number(f->dir.generation);logline("");
    }
    Settings *p=&DESK_MEMORY->settings;
    if(p->open){
        logline("SETTINGS");
        number(p->row);
        for(unsigned i=0;i<PREF_COUNT;i++) number(p->current.v[i]);
        number(p->error);number(p->invalid);logline("");
    }
    Center *c=&DESK_MEMORY->center;
    if(c->open){
        logline("CENTER");
        number(c->row);number(c->pending);number(c->status);
        number(c->bytes[0]);number(c->bytes[1]);number(c->code);number(c->result);logline("");
    }
    logline("COMPOSE");
    number(stats.tiles);number(stats.changed);number(stats.writes);logline("");
    __asm__ volatile("sfence":::"memory");
    int active=wm_active(w);
    Utilities *u=&DESK_MEMORY->tools;
    if(u->open){
        logline("TOOLS");number(u->tab);number(u->len);number((U32)u->calc.value);
        number(u->changed[NOTES]);number(u->changed[PAINT]);number(u->status[u->tab]);number(u->confirm);logline("");
    }
    logline("DESKTOP");
    number(w->count);number(active+1);number(w->grab);
    if(active>=0){
        const Pane *p=w->panes+active;
        Bounds r=wm_rect(p);
        number(r.x);number(r.y);number(r.w);number(r.h);number(p->changes);
    }
    logline("");
}
__attribute__((noreturn)) static void interactive(Display d,FrameSurface s,U32 result){
    (void)result;
    for(unsigned i=0;i<sizeof(DeskMemory);i+=PAGE)
        require_memory(page_create((Frames *)STATE,(U64)DESK_MEMORY+i,true)!=0);
    DESK_MEMORY->ready=false;
    Disk disk={0};
    Store store={0};
    if(disk_start(&disk)) store=(Store){transfer,&disk,0,0};
    Files *files=&DESK_MEMORY->files;
    /* Fresh heap pages are zeroed. Avoid a large preview temporary on the stack. */
    files->mode=FM_CLOSED;
    files->dirty=false;
    Hal h;
    Workspace w={0};
    Store config=store;
    config.app=1;
    Settings *prefs=&DESK_MEMORY->settings;
    settings_load(prefs,config);
    Center *center=&DESK_MEMORY->center;
    center->open=center->dirty=false;
    Utilities *tools=&DESK_MEMORY->tools;
    tools->open=tools->dirty=false;
    center->incoming=0;
    vm_external(center->source,&center->incoming,"opt/sunless/app",PAGE);
    unsigned start=prefs->current.v[STARTUP];
    for(unsigned i=0;i<(start==1?0u:start==2?WM_CAP:2u);i++) wm_open(&w);
    app_probe();
    if(!ps2_start()) stop(7);
    Host host={0};
    bus_start(&host,(const Boot *)COPY);
    HalServices svc={NULL,native_time,native_wait,native_diagnostic,&CLOCK->save_until};
    require_memory(hal_init(&h,svc,d,(volatile U32 *)SCANOUT,s,INPUT_QUEUE,(Store){0}));
    h.devices.x=148;h.devices.y=188;
    out8(0x21,0xf8);
    __asm__ volatile("sti":::"memory");
    AppState apps[WM_CAP]={0};
    app_round(apps,&w);
    desktop_draw(&h,&w);
    U64 next=CLOCK->ticks+10;
    U64 poll=0;
    for(;;){
        irq_save();
        if(CLOCK->ticks>=next){
            next=CLOCK->ticks+10;
            if(!app_round(apps,&w)) desktop_draw(&h,&w);
        }
        if(host.active && CLOCK->ticks>=poll){
            poll=CLOCK->ticks+5;
            __asm__ volatile("sti":::"memory");
            service(&host);
            irq_save();
        }
        require_memory(hal_pump(&h));
        InputEvent e=h.event;
        if(e.kind==NONE){
            __asm__ volatile("sti; hlt":::"memory");
            continue;
        }
        __asm__ volatile("sti":::"memory");
        if(e.kind==UP) continue;
        if(tools->open){
            tools_event(tools,store,e,h.devices.x,h.devices.y,h.devices.held[29]||h.devices.held[157],
                        h.devices.held[42]||h.devices.held[54]);
        }else if(center->open){
            center_event(center,&w,config,e,h.devices.x,h.devices.y,example_slb,sizeof example_slb,center_vm);
        }else if(prefs->open){
            settings_event(prefs,config,e,h.devices.x,h.devices.y);
        }else if(files->mode){
            file_event(files,store,e,h.devices.x,h.devices.y);
        }else if(!w.grab && ((e.kind==DOWN && e.key==87) ||
                 (e.kind==POINTER && (e.pressed&1) && h.devices.y<WM_TOP && h.devices.x<101))){
            w.menu=0;
            tools_open(tools,store);
        }else if(!w.grab && ((e.kind==DOWN && e.key==68) ||
                 (e.kind==POINTER && (e.pressed&1) && h.devices.y<WM_TOP &&
                  h.devices.x>=246 && h.devices.x<308))){
            w.menu=0;
            center_open(center,config);
        }else if(!w.grab && ((e.kind==DOWN && e.key==67) ||
                 (e.kind==POINTER && (e.pressed&1) && h.devices.y<WM_TOP &&
                  h.devices.x>=101 && h.devices.x<176))){
            w.menu=0;
            prefs->open=prefs->dirty=true;
            prefs->row=0;
        }else if(!w.grab && ((e.kind==DOWN && e.key==66) ||
                 (e.kind==POINTER && (e.pressed&1) && h.devices.y<WM_TOP &&
                  h.devices.x>=179 && h.devices.x<244))){
            w.menu=0;
            file_refresh(files,store);
        }else if(!desktop_event(&w,e,&h.devices,prefs->current.v[KEY_STEP])){
            wm_cancel(&w);
            logline("DESKTOP REJECT");
        }
        app_round(apps,&w);
        desktop_draw(&h,&w);
    }
}
