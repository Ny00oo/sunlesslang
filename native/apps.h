#pragma once
#include "wm.h"
#include "scheduler.h"

enum { APP_PAGES=((WM_WIDTH-8)*(WM_BOTTOM-WM_TOP-25)*4+PAGE-1)/PAGE,
       APP_BUDGET=16 };
_Static_assert(TASKS==WM_CAP+1 && APP_PAGES+8<512,"desktop task layout");

typedef struct {
    U64 handle,sequence;
    U32 id,generation,change;
    int width,height;
    bool render;
} AppFrame;
typedef struct {
    U64 sequence;
    U32 generation,change;
    int width,height;
} AppState;

static inline AppFrame app_request(const AppState *a,const Pane *p,unsigned id,U64 handle){
    Bounds r=wm_rect(p);
    int w=r.w-8,h=r.h-25;
    return (AppFrame){handle,a->sequence,id,p->generation,p->changes,w,h,
                      !a->sequence || a->change!=p->changes || a->width!=w || a->height!=h};
}
static inline bool app_accept(AppState *a,const AppFrame *f,const Pane *p,unsigned id,
                              const Task *t){
    AppFrame want=app_request(a,p,id,token(t,id+1));
    if(!p->opened || p->hidden || a->generation!=p->generation ||
       t->cpu.di!=want.handle || f->handle!=want.handle || f->id!=id ||
       f->generation!=want.generation || f->change!=want.change ||
       f->width!=want.width || f->height!=want.height ||
       !f->sequence || f->sequence!=a->sequence+1) return false;
    *a=(AppState){f->sequence,p->generation,p->changes,f->width,f->height};
    return true;
}
