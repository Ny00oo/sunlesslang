#pragma once
#include "input.h"

/* Fixed desktop coordinates. Only integer values cross the privilege boundary. */
enum { WM_CAP=4, WM_WIDTH=400, WM_TOP=20, WM_BOTTOM=272, WM_MIN_W=126, WM_MIN_H=86 };
enum { WM_IDLE, WM_MOVE, WM_SIZE, WM_MIN, WM_MAX, WM_CLOSE, WM_BODY };
typedef struct { int x,y,w,h; } Bounds;
typedef struct {
    Bounds rect;
    U32 generation,opened,hidden,full,changes,fade;
} Pane;
typedef struct {
    Pane panes[WM_CAP];
    int order[WM_CAP],count,grab,anchor_x,anchor_y;
    Bounds original;
    unsigned menu,selection,restore;
} Workspace;
typedef struct {
    Workspace state;
    InputEvent event;
    int x,y,shift,alt,step;
} WMRequest;
_Static_assert(sizeof(WMRequest)<=PAGE,"workspace ABI");

static inline int wm_clamp(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
static inline bool wm_bounds(Bounds r){
    return r.w>=WM_MIN_W && r.w<=WM_WIDTH && r.h>=WM_MIN_H && r.h<=WM_BOTTOM-WM_TOP &&
           r.x>=0 && r.x<=WM_WIDTH-r.w && r.y>=WM_TOP && r.y<=WM_BOTTOM-r.h;
}
static inline Bounds wm_rect(const Pane *p){
    return p->full?(Bounds){0,WM_TOP,WM_WIDTH,WM_BOTTOM-WM_TOP}:p->rect;
}
static inline int wm_active(const Workspace *w){
    for(int i=w->count-1;i>=0;i--) if(!w->panes[w->order[i]].hidden) return w->order[i];
    return -1;
}
static inline bool wm_valid(const Workspace *w){
    if((unsigned)w->count>WM_CAP || (unsigned)w->grab>WM_BODY) return false;
    if(w->menu>1 || w->selection>=WM_CAP || (w->menu && w->grab) ||
       w->restore>=(1u<<WM_CAP)) return false;
    unsigned seen=0;
    for(int i=0;i<w->count;i++){
        unsigned id=w->order[i];
        if(id>=WM_CAP || (seen&(1u<<id))) return false;
        seen|=1u<<id;
    }
    for(unsigned i=0;i<WM_CAP;i++){
        const Pane *p=w->panes+i;
        if(p->opened!=((seen>>i)&1) || p->full>1 || p->hidden>1 || p->fade>2) return false;
        if((w->restore>>i&1) && (!p->opened || !p->hidden)) return false;
        if(p->opened && (!p->generation || !wm_bounds(p->rect))) return false;
    }
    return !w->grab || (wm_active(w)>=0 && wm_bounds(w->original) &&
           (unsigned)w->anchor_x<WM_WIDTH && (unsigned)w->anchor_y<300);
}
static inline void wm_cancel(Workspace *w){
    int id=wm_active(w);
    if(id>=0 && (w->grab==WM_MOVE || w->grab==WM_SIZE)) w->panes[id].rect=w->original;
    w->grab=WM_IDLE;
}
static inline void wm_raise(Workspace *w,int id){
    if((unsigned)id>=WM_CAP || !w->panes[id].opened) return;
    wm_cancel(w);
    int i=0;
    while(w->order[i]!=id) i++;
    for(;i<w->count-1;i++) w->order[i]=w->order[i+1];
    w->order[i]=id;
    w->restore=0;
    w->panes[id].hidden=0;
}
static inline int wm_launch(Workspace *w,int id){
    static const Bounds initial[WM_CAP]={
        {18,39,185,137},{178,113,202,140},{45,119,189,131},{185,37,177,128}
    };
    if((unsigned)id>=WM_CAP) return -1;
    Pane *p=w->panes+id;
    if(p->opened){wm_raise(w,id);return id;}
    if(p->generation==UINT32_MAX) return -1;
    w->restore=0;
    wm_cancel(w);
    *p=(Pane){.rect=initial[id],.generation=p->generation+1,.opened=1};
    w->order[w->count++]=id;
    return id;
}
static inline int wm_open(Workspace *w){
    for(int i=0;i<WM_CAP;i++)
        if(!w->panes[i].opened && wm_launch(w,i)>=0) return i;
    return -1;
}
static inline bool wm_close(Workspace *w,int id,U32 generation){
    if((unsigned)id>=WM_CAP || !w->panes[id].opened || generation!=w->panes[id].generation) return false;
    wm_cancel(w);
    int i=0;
    while(w->order[i]!=id) i++;
    w->count--;
    for(;i<w->count;i++) w->order[i]=w->order[i+1];
    w->restore&=~(1u<<id);
    w->panes[id].opened=0;
    return true;
}
static inline int wm_hit(const Workspace *w,int x,int y){
    for(int i=w->count-1;i>=0;i--){
        int id=w->order[i];
        const Pane *p=w->panes+id;
        Bounds r=wm_rect(p);
        if(!p->hidden && x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h) return id;
    }
    return -1;
}
static inline int wm_zone(const Pane *p,int x,int y){
    Bounds r=wm_rect(p);
    if(y<r.y+19){
        int right=r.x+r.w-x;
        if(right<=17) return WM_CLOSE;
        if(right<=33) return WM_MAX;
        if(right<=49) return WM_MIN;
        return p->full?WM_IDLE:WM_MOVE;
    }
    return !p->full && x>=r.x+r.w-12 && y>=r.y+r.h-12?WM_SIZE:WM_BODY;
}
static inline void wm_adjust(Pane *p,Bounds r,int dx,int dy,bool size){
    if(p->full) return;
    if(size){
        r.w=wm_clamp(r.w+dx,WM_MIN_W,WM_WIDTH-r.x);
        r.h=wm_clamp(r.h+dy,WM_MIN_H,WM_BOTTOM-r.y);
    }else{
        r.x=wm_clamp(r.x+dx,0,WM_WIDTH-r.w);
        r.y=wm_clamp(r.y+dy,WM_TOP,WM_BOTTOM-r.h);
    }
    p->rect=r;
}
static inline void wm_action(Workspace *w,int action){
    int id=wm_active(w);
    if(id<0) return;
    Pane *p=w->panes+id;
    if(action==WM_MIN) p->hidden=1;
    if(action==WM_MAX) p->full^=1;
    if(action==WM_CLOSE) wm_close(w,id,p->generation);
    if(action==WM_BODY) p->changes++;
}
enum { MENU_X=6, MENU_Y=71, MENU_W=176, MENU_H=196, ROW_Y=38, ROW_H=31 };
static inline void wm_desktop(Workspace *w){
    unsigned saved=w->restore;
    w->restore=w->menu=0;
    for(unsigned i=0;i<WM_CAP;i++){
        Pane *p=w->panes+i;
        if(saved){
            if(saved>>i&1) p->hidden=0;
        }else if(p->opened && !p->hidden){
            w->restore|=1u<<i;
            p->hidden=1;
        }
    }
}
/* Modal input never reaches an application underneath the launcher. */
static inline bool shell_event(Workspace *w,InputEvent e,int x,int y){
    bool click=e.kind==POINTER && (e.pressed&1);
    int key=e.kind==DOWN?e.key:0;
    if(key==59 || (click && x<40 && y>=WM_BOTTOM)){
        w->menu^=1;
        w->selection=0;
        return true;
    }
    if(key==65 || (click && y<WM_TOP && x>=310)){
        wm_desktop(w);
        return true;
    }
    if(!w->menu) return false;
    if(key==0xc8 || key==KEY_LEFT) w->selection=(w->selection+WM_CAP-1)%WM_CAP;
    if(key==0xd0 || key==KEY_RIGHT || key==KEY_TAB) w->selection=(w->selection+1)%WM_CAP;
    if(key==KEY_ENTER || key==KEY_SPACE || key==KEY_PAD_ENTER){
        wm_launch(w,w->selection);
        w->menu=0;
    }
    if(e.kind==POINTER){
        bool inside=x>=MENU_X && x<MENU_X+MENU_W && y>=MENU_Y && y<MENU_Y+MENU_H;
        bool row=inside && y>=MENU_Y+ROW_Y && y<MENU_Y+ROW_Y+WM_CAP*ROW_H;
        if(row) w->selection=(y-MENU_Y-ROW_Y)/ROW_H;
        if(click){
            if(row) wm_launch(w,w->selection);
            if(row || !inside) w->menu=0;
        }
    }
    return true;
}
static inline void wm_step(WMRequest *q){
    Workspace *w=&q->state;
    InputEvent e=q->event;
    int x=q->x,y=q->y;
    if(e.kind==RESET || (e.kind==DOWN && e.key==KEY_ESC)){w->menu=0;wm_cancel(w);return;}
    if(!w->grab && shell_event(w,e,x,y)) return;
    if(e.kind==DOWN && !w->grab){
        int id=wm_active(w);
        if(e.key==KEY_TAB){
            if(w->count) wm_raise(w,w->order[0]);
        }else if(e.key==60) wm_open(w);
        else if(e.key==61) wm_action(w,WM_MIN);
        else if(e.key==62) wm_action(w,q->alt?WM_CLOSE:WM_MAX);
        else if(e.key==63) wm_action(w,WM_CLOSE);
        else if(e.key==64 && id>=0) w->panes[id].fade=(w->panes[id].fade+1)%3;
        else if(e.key==KEY_ENTER || e.key==KEY_SPACE) wm_action(w,WM_BODY);
        else if(id>=0){
            int step=q->step==1?4:q->step==2?16:8;
            int dx=e.key==KEY_LEFT?-step:e.key==KEY_RIGHT?step:0;
            int dy=e.key==0xc8?-step:e.key==0xd0?step:0;
            wm_adjust(&w->panes[id],w->panes[id].rect,dx,dy,q->shift);
        }
    }
    if(e.kind!=POINTER) return;
    if(e.pressed&1){
        if(y>=WM_BOTTOM){
            wm_cancel(w);
            if(x<40) return;
            else{
                int id=(x-40)/90;
                if((unsigned)id<WM_CAP){
                    if(id==wm_active(w)) wm_action(w,WM_MIN);
                    else wm_launch(w,id);
                }
            }
            return;
        }
        int id=wm_hit(w,x,y);
        if(id<0) return;
        wm_raise(w,id);
        Pane *p=&w->panes[id];
        w->grab=wm_zone(p,x,y);
        w->anchor_x=x; w->anchor_y=y; w->original=p->rect;
    }
    if(!w->grab) return;
    int id=wm_active(w),action=w->grab;
    Pane *p=&w->panes[id];
    if(action==WM_MOVE || action==WM_SIZE)
        wm_adjust(p,w->original,x-w->anchor_x,y-w->anchor_y,action==WM_SIZE);
    if(e.released&1){
        w->grab=WM_IDLE;
        if(wm_hit(w,x,y)==id && action==wm_zone(p,x,y)) wm_action(w,action);
    }
}
