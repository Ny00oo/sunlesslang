#pragma once
#include "compositor.h"
#include "scene.h"
#include "wm.h"
static const char *const wm_names[]={"ORBIT","RIDGE","SWATCH","PULSE"};
#include "app_pixels.h"

static void preview(FrameSurface s,Bounds r,unsigned id,U32 change){
    int width=r.w-8,height=r.h-25;
    U32 *dst=s.pixels+(r.y+21)*s.stride+r.x+4;
#if !__STDC_HOSTED__
    (void)change;
    const U32 *src=app_buffer(id);
    for(int y=0;y<height;y++) for(int x=0;x<width;x++)
        dst[y*s.stride+x]=src[y*width+x]&0xffffff;
#else
    app_pixels(dst,s.stride,width,height,id,change);
#endif
}
static void pane_draw(FrameSurface s,const Pane *p,int id,bool active){
    Bounds r=wm_rect(p);
    r.x=6;r.y=4;
    int x=r.x,y=r.y,right=x+r.w,bottom=y+r.h;
    U32 ink=0x10152d,accent=active?wm_tint[id]:0x536181;
    U32 text=active?ink:0xe4e8ff;
    box(s,x,y,r.w,r.h,accent);
    box(s,x+1,y+19,r.w-2,r.h-20,ink);
    box(s,x+7,y+6,7,7,text);
    box(s,x+9,y+8,3,3,accent);
    title(s,wm_names[id],x+20,y+6,1,7,text);
    box(s,right-44,y+12,7,1,text);
    box(s,right-29,y+6,8,7,text);
    box(s,right-28,y+7,6,5,accent);
    if(p->full) box(s,right-31,y+8,1,7,text);
    title(s,"X",right-11,y+6,1,6,text);
    preview(s,r,id,p->changes);
    if(!p->full) for(int j=0;j<3;j++)
        box(s,right-4-j*3,bottom-4,2,2,accent);
}
#include "shell.h"
#include "file_panel.h"
#include "settings_panel.h"
#include "center_panel.h"
#include "tools_panel.h"
_Static_assert(AC_W*AC_H<=FM_W*FM_H,"shared modal surface");

// Guard space around each pane holds a soft shadow. No pixels are shared with guests.
enum { PITCH=CX+12, SURFACE_WORDS=PITCH*(WM_BOTTOM-WM_TOP+12) };
typedef struct {
    U32 background[CX*CY],surfaces[WM_CAP][SURFACE_WORDS],pointer[560],menu[MENU_W*MENU_H];
    U32 panel[FM_W*FM_H];
    Files files;
    Center center;
    Utilities tools;
    Settings settings;
    Workspace old;
    int x,y;
    bool ready;
} DeskMemory;
_Static_assert(CX==(int)W && CY==(int)H && WM_CAP+2==MAX_LAYERS,"desktop layer layout");
_Static_assert(sizeof(DeskMemory)<3*1024*1024,"compositor quota");

static void cache_window(U32 *pixels,const Pane *p,int id,bool active){
    Bounds r=wm_rect(p);
    FrameSurface s={pixels,r.w+12,r.h+12,PITCH};
    pane_draw(s,p,id,active);
    for(int y=0;y<s.height;y++) for(int x=0;x<s.width;x++){
        int dx=x<6?6-x:x>=6+r.w?x-5-r.w:0;
        int dy=y<4?4-y:y>=4+r.h?y-3-r.h:0;
        U32 *pixel=pixels+y*PITCH+x;
        if(!dx && !dy){
            int a=x-6,b=y-4;
            if(a>r.w/2) a=r.w-1-a;
            if(b>r.h/2) b=r.h-1-b;
            if(a+b>=2 || p->full){*pixel|=0xff000000u;continue;}
            if(a+b==1){*pixel=(*pixel&0xffffff)|0x85000000u;continue;}
        }
        int distance=dx+(y<4?dy+3:dy);
        unsigned alpha=distance<9?(9-distance)*(9-distance)*2:0;
        *pixel=p->full?0:(alpha<<24)|0x040619;
    }
}
static Layer window_layer(DeskMemory *m,const Pane *p,int id){
    Bounds r=wm_rect(p);
    int top=r.y-4,skip=top<WM_TOP?WM_TOP-top:0;
    int bottom=top+r.h+12;
    if(bottom>WM_BOTTOM) bottom=WM_BOTTOM;
    return (Layer){m->surfaces[id]+skip*PITCH,SURFACE_WORDS-skip*PITCH,
                   r.x-6,top+skip,r.w+12,bottom-top-skip,PITCH,255-51*p->fade};
}
static bool visible(const Pane *p){return p->opened && !p->hidden;}
static void dirty_pane(Damage *d,Bounds r){
    damage(d,r.x-6,r.y-4,r.w+12,r.h+12);
}
static bool desktop_paint(DeskMemory *m,const Workspace *w,int x,int y,U32 *back,
                          Display display,volatile U32 *out,PaintStats *stats){
    if(!wm_valid(w) || (unsigned)x>=CX || (unsigned)y>=CY || !display_valid(display)) return false;
    Utilities *u=&m->tools;
    if(u->open && (w->menu || m->files.mode || m->settings.open || m->center.open || u->tab>=TOOL_COUNT)) return false;
    Center *center=&m->center;
    if(center->open && (w->menu || m->files.mode || m->settings.open || center->row>=AC_ROWS)) return false;
    Settings *prefs=&m->settings;
    if(!prefs_valid(prefs->current) || (prefs->open && (w->menu || m->files.mode))) return false;
    const Byte *v=prefs->current.v;
    int scale=1+v[POINTER_SIZE];
    bool first=!m->ready || prefs->redraw;
    prefs->redraw=false;
    FrameSurface bg={m->background,CX,CY,CX};
    if(first){
        m->old=(Workspace){0};
        if(v[WALL]==2) box(bg,0,0,CX,CY,0x111931);
        else{
            landscape(bg,display);
            if(v[WALL]==1) for(unsigned i=0;i<CX*CY;i++){
                U32 c=m->background[i];
                unsigned luma=(3*((c>>16)&255)+6*((c>>8)&255)+(c&255))/10;
                m->background[i]=blend(0x05132f,0x82eed3,luma,255);
            }
        }
        U32 glyph[140]={0};
        cursor((FrameSurface){glyph,10,14,10},0,0);
        FrameSurface arrow={m->pointer,10*scale,14*scale,10*scale};
        for(int i=0;i<140;i++){
            U32 c=glyph[i];
            if(c==0xffffff && v[POINTER_COLOR]) c=v[POINTER_COLOR]==1?0x82eed3:0xffcf99;
            box(arrow,(i%10)*scale,(i/10)*scale,scale,scale,c?c|0xff000000u:0);
        }
    }
    const Workspace *old=&m->old;
    int active=wm_active(w),previous=wm_active(old);
    Damage d={0};
    bool controls=w->menu!=old->menu || w->restore!=old->restore || first || active!=previous || old->count!=w->count;
    int rank[WM_CAP]={0};
    for(int j=0;j<old->count;j++) rank[old->order[j]]=j+1;
    for(int j=0;j<w->count;j++) rank[w->order[j]]-=j+1;
    for(int i=0;i<WM_CAP;i++){
        const Pane *p=w->panes+i,*q=old->panes+i;
        controls|=p->opened!=q->opened || p->hidden!=q->hidden;
        Bounds a=wm_rect(p),b=wm_rect(q);
        bool draw=visible(p) && (!visible(q) || p->generation!=q->generation ||
                  p->changes!=q->changes || p->full!=q->full || a.w!=b.w || a.h!=b.h ||
                  (active==i)!=(previous==i));
        if(draw || rank[i] || visible(p)!=visible(q) || a.x!=b.x || a.y!=b.y || p->fade!=q->fade){
            if(visible(q)) dirty_pane(&d,b);
            if(visible(p)) dirty_pane(&d,a);
        }
        if(draw){
            cache_window(m->surfaces[i],p,i,active==i);
            if(v[NO_SHADOW]) for(int j=0;j<a.h+12;j++) for(int k=0;k<a.w+12;k++)
                if(j<4 || j>=a.h+4 || k<6 || k>=a.w+6) m->surfaces[i][j*PITCH+k]=0;
        }
    }
    if(controls){
        bars(bg,w);
        damage(&d,0,0,CX,WM_TOP);
        damage(&d,0,WM_BOTTOM,CX,CY-WM_BOTTOM);
    }
    if(!first && (x!=m->x || y!=m->y)){
        damage(&d,m->x,m->y,10*scale,14*scale);
        damage(&d,x,y,10*scale,14*scale);
    }
    Layer layers[MAX_LAYERS];
    unsigned n=0;
    for(int j=0;j<w->count;j++){
        int id=w->order[j];
        if(visible(w->panes+id)) layers[n++]=window_layer(m,w->panes+id,id);
    }
    if(w->menu!=old->menu || (w->menu && (controls || w->selection!=old->selection))){
        damage(&d,MENU_X,MENU_Y,MENU_W,MENU_H);
        if(w->menu) launcher(m->menu,w);
    }
    if(w->menu) layers[n++]=(Layer){m->menu,MENU_W*MENU_H,MENU_X,MENU_Y,MENU_W,MENU_H,MENU_W,255};
    if(m->files.dirty){
        damage(&d,FM_X,FM_Y,FM_W,FM_H);
        if(m->files.mode) file_panel(m->panel,&m->files);
        m->files.dirty=false;
    }
    if(m->files.mode){
        if(w->menu) return false;
        layers[n++]=(Layer){m->panel,FM_W*FM_H,FM_X,FM_Y,FM_W,FM_H,FM_W,255};
    }
    if(prefs->dirty || (first && prefs->open)){
        damage(&d,PREF_X,PREF_Y,PREF_W,PREF_H);
        if(prefs->open) settings_panel(m->panel,prefs);
        prefs->dirty=false;
    }
    if(prefs->open) layers[n++]=(Layer){m->panel,PREF_W*PREF_H,PREF_X,PREF_Y,PREF_W,PREF_H,PREF_W,255};
    if(center->dirty || (center->open && controls)){
        damage(&d,AC_X,AC_Y,AC_W,AC_H);
        if(center->open) center_panel(m->panel,center,w);
        center->dirty=false;
    }
    if(center->open) layers[n++]=(Layer){m->panel,AC_W*AC_H,AC_X,AC_Y,AC_W,AC_H,AC_W,255};
    if(u->dirty || (first && u->open)){
        damage(&d,FM_X,FM_Y,FM_W,FM_H);
        if(u->open) tools_panel(m->panel,u);
        u->dirty=false;
    }
    if(u->open) layers[n++]=(Layer){m->panel,FM_W*FM_H,FM_X,FM_Y,FM_W,FM_H,FM_W,255};
    layers[n++]=(Layer){m->pointer,560,x,y,10*scale,14*scale,10*scale,255};
    if(!compose(m->background,back,layers,n,d,first,display,out,stats)) return false;
    m->old=*w;m->x=x;m->y=y;m->ready=true;
    return true;
}
