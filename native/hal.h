#pragma once
#include "services.h"
#include "irq.h"
#include "framebuffer.h"
#include "input.h"
#include "savefs.h"
#include "../runtime/window.h"

enum { HAL_HZ=1000000000 };
typedef struct {
    void *context;
    U64 (*now)(void *);
    bool (*sleep_until)(void *,U64);
    void (*diagnose)(void *,unsigned);
    volatile U64 *save_until;
} HalServices;
typedef struct {
    FrameSurface surface;
    Display display;
    volatile U32 *output;
    U32 digest;
    HalServices services;
    Store storage;
    WindowState window;
    volatile InputQueue *queue;
    Devices devices;
    InputEvent event;
    bool reset;
} Hal;

static inline bool hal_surface(void *ctx,FrameSurface *out){
    Hal *h=ctx;
    if(!out || !h->window.opened || h->window.closed) return false;
    *out=h->surface;
    return true;
}
static inline FrameSource hal_source(Hal *h){return (FrameSource){h,hal_surface};}
static inline bool hal_time(void *ctx,int64_t *ticks){
    Hal *h=ctx;
    if(!ticks || h->window.closed) return false;
    U64 now=h->services.now(h->services.context);
    if(now>INT64_MAX) return false;
    *ticks=(int64_t)now;
    return true;
}
static inline bool hal_wait(void *ctx,int64_t ticks,int64_t hz){
    Hal *h=ctx;
    int64_t now;
    return hz==HAL_HZ && ticks>=0 && hal_time(h,&now) && ticks<=INT64_MAX-now &&
           h->services.sleep_until(h->services.context,(U64)(ticks+now));
}
static inline bool hal_view(Hal *h,FrameView v){
    return h->window.opened && !h->window.closed && v.pixels==h->surface.pixels &&
           v.width==h->surface.width && v.height==h->surface.height && v.stride==h->surface.stride;
}
static inline bool hal_present(void *ctx,FrameView v){
    Hal *h=ctx;
    return hal_view(h,v) && present(h->display,h->output,v,&h->digest);
}
/* Only a validated, pinned surface may be used for dirty scanlines. */
static inline void hal_rows(Hal *h,int top,int bottom){
    Display d=h->display;
    FrameSurface s=h->surface;
    if(h->window.closed || !h->window.opened || top<0 || bottom<=top || top>=s.height) return;
    if(bottom>s.height) bottom=s.height;
    U32 first=(top*d.height+s.height-1)/s.height;
    U32 end=(bottom*d.height+s.height-1)/s.height;
    for(U32 y=first;y<end;y++){
        const U32 *row=s.pixels+(y*s.height/d.height)*s.stride;
        for(U32 x=0;x<d.width;x++){
            U32 v=row[x*s.width/d.width]&0xffffff;
            h->output[y*d.stride+x]=d.format?v:((v&255)<<16)|(v&0xff00)|(v>>16);
        }
    }
}
static inline int hal_key(int key){
    static const char keys[]="\0\0" "1234567890" "\0\0\0\0" "QWERTYUIOP"
                             "\0\0\0\0" "ASDFGHJKL" "\0\0\0\0\0" "ZXCVBNM";
    if((unsigned)key<sizeof keys && keys[key]) return keys[key];
    switch(key){
        case KEY_TAB:return 9;
        case KEY_ESC:return 27;
        case KEY_ENTER:case KEY_PAD_ENTER:return 13;
        case KEY_SPACE:return 32;
        case 42:case 54:return 16;
        case 29:case 157:return 17;
        case KEY_LEFT:return 37;
        case 200:return 38;
        case KEY_RIGHT:return 39;
        case 208:return 40;
        default:return 0;
    }
}
/* The owner serializes queue access with the local IRQ producer. */
static inline void hal_focus(Hal *h,bool focused){
    U64 flags=irq_save();
    h->queue->read=h->queue->write;
    h->queue->lost=false;
    devices_reset(&h->devices);
    h->event=(InputEvent){.kind=RESET};
    h->reset=true;
    window_focus(&h->window,false);
    if(focused) window_focus(&h->window,true);
    irq_restore(flags);
}
static inline bool hal_open(void *ctx){
    Hal *h=ctx;
    window_focus(&h->window,true);
    return true;
}
static inline void hal_close(void *ctx){hal_focus(ctx,false);}
static inline bool hal_poll(void *ctx){
    Hal *h=ctx;
    WindowState *w=&h->window;
    if(!w->focused){
        hal_focus(h,false);
        return true;
    }
    if(h->reset){
        h->reset=false;
        h->event=(InputEvent){.kind=RESET};
        return true;
    }
    Devices *d=&h->devices;
    InputEvent e=input_next(h->queue,d,w->width,w->height);
    h->event=e;
    if(e.kind==RESET){
        window_focus(w,false);
        window_focus(w,true);
    }else if(e.kind==DOWN || e.kind==UP){
        int key=hal_key(e.key);
        bool held=e.kind==DOWN;
        if(key==16) held=d->held[42]||d->held[54];
        if(key==17) held=d->held[29]||d->held[157];
        if(key==13) held=d->held[KEY_ENTER]||d->held[KEY_PAD_ENTER];
        if(key) window_key(w,key,held);
    }else if(e.kind==POINTER){
        window_pointer(w,(WindowView){0,0,w->width,w->height},d->x,d->y,d->buttons&1,d->buttons&2);
        input_button(&w->input,258,(d->buttons&4)!=0);
    }
    return true;
}
static inline bool hal_pump(void *ctx){
    U64 flags=irq_save();
    bool open=window_poll(&((Hal *)ctx)->window);
    irq_restore(flags);
    return open;
}
static inline FrameHost hal_host(Hal *h){
    return (FrameHost){h,hal_time,hal_wait,hal_pump,hal_present};
}
static inline bool hal_init(Hal *h,HalServices services,Display d,volatile U32 *out,
                            FrameSurface s,volatile InputQueue *q,Store store){
    if(!h || !services.now || !services.sleep_until || !services.diagnose || !services.save_until ||
       !display_valid(d) || !out || !q || !s.pixels || s.width<1 ||
       s.height<1 || s.height>4096 || s.stride<s.width || s.stride>8192) return false;
    memset(h,0,sizeof *h);
    h->services=services; h->surface=s; h->display=d; h->output=out;
    h->queue=q; h->storage=store;
    h->window.host=(WindowHost){h,hal_open,hal_poll,NULL,NULL,hal_close};
    h->window.width=s.width;
    h->window.height=s.height;
    return window_open(&h->window);
}
static inline Result hal_read(Hal *h,const char *name,Byte *bytes,U32 cap,U32 *length){
    Store s=h->storage;
    if(h->window.closed || !s.io) return DENIED;
    return load_file(s,s.profile,s.app,name,bytes,cap,length);
}
static inline Result hal_write(Hal *h,const char *name,const Byte *bytes,U32 size,Change op){
    Store s=h->storage;
    if(h->window.closed || !s.io) return DENIED;
    return change_file(s,s.profile,s.app,name,bytes,size,op);
}

/* One synchronous runtime/save.c operation at a time on the bootstrap CPU. */
static inline bool hal_codec_begin(Hal *h,U64 budget_ns){
    HalServices svc=h->services;
    U64 now=svc.now(svc.context);
    if(h->window.closed || *svc.save_until || !budget_ns || budget_ns>5000000000ULL ||
       now>UINT64_MAX-budget_ns) return false;
    *svc.save_until=now+budget_ns;
    return true;
}
static inline void hal_codec_end(Hal *h){*h->services.save_until=0;}
