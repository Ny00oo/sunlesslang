#pragma once
#include "compositor.h"
#include "scene.h"
#include "wm.h"
static const char *const wm_names[]={"ORBIT","RIDGE","SWATCH","PULSE"};
static const U32 wm_tint[]={0x82eed3,0xffbd89,0xc3a3ff,0x89c7ff};


static void preview(FrameSurface s,Bounds r,unsigned id,U32 change){
    int x=r.x+4,y=r.y+21,width=r.w-8,height=r.h-25;
    U32 tint=wm_tint[(id+change)%4];
    int scale=(width<height?width:height)/10;
    for(int j=0;j<height;j++) for(int i=0;i<width;i++){
        int dx=i-width/2,dy=j-height/2;
        U32 color=0x10152d;
        if(id==0){
            int d=dx*dx+dy*dy;
            if(noise(j*411+i)%107==1) color=0x7882a6;
            for(int k=3;k<=5;k+=2){
                int radius=k*scale;
                if(d>=radius*radius && d<radius*radius+radius*2) color=0x334a6a;
            }
            if(d<=4*scale*scale) color=blend(tint,0x214578,dy+2*scale,4*scale);
            int a=dx-3*scale,b=dy+4*scale;
            if(a*a+b*b<=scale*scale/5) color=0xffc28c;
            if(dx+3*scale>=0 && dx+3*scale<5 && dy>=0 && dy<5) color=tint;
            if(dx>-4*scale && dx<4*scale && (dy*4+dx+1600)%1600<8) color=0xffe6be;
        }else if(id==1){
            color=blend(0x483568,tint,j,height);
            int a=dx-width/5,b=dy+height/6;
            if(a*a+b*b<3*scale*scale) color=0xffefca;
            for(int layer=0;layer<3;layer++){
                int m=(i+layer*35+(change%7)*7)%90-45;
                if(m<0) m=-m;
                if(j>height*(36+layer*18)/100+m*height/136+(int)(noise(i/3+layer)%4))
                    color=layer==0?0x804d70:layer==1?0x43335d:0x1c2041;
            }
        }else if(id==2){
            int col=i*4/width,row=j*3/height;
            if(i*4%width>9 && j*3%height>9)
                color=blend(wm_tint[(col+change)%4],0x10152d,row,4);
        }else{
            int h=noise(i/6+change)%((unsigned)height/2);
            if(i%6<4 && dy>=-h && dy<=h) color=blend(tint,0x566db0,j,height);
        }
        dot(s,x+i,y+j,color);
    }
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
static void bars(FrameSurface s,const Workspace *w){
    int active=wm_active(w);
    box(s,0,0,W,WM_TOP,0x090f21);
    title(s,"SUNLESS   M18.1",7,6,1,6,0xffdda3);
    title(s,"TAB FOCUS  F2 NEW  F3 MIN  F4 MAX  F5 X  F6 FADE",112,6,1,6,0xc2cbe6);
    box(s,0,WM_BOTTOM,W,H-WM_BOTTOM,0x090f21);
    title(s,"NEW",10,283,1,7,0x8febd7);
    for(int i=0;i<WM_CAP;i++){
        const Pane *p=w->panes+i;
        int x=40+90*i;
        if(!p->opened) continue;
        box(s,x,276,87,20,i==active?0x344263:0x1b2440);
        box(s,x+7,283,6,p->hidden?2:6,wm_tint[i]);
        title(s,wm_names[i],x+20,283,1,7,0xf5ebdf);
        if(active==i) box(s,x,294,87,2,wm_tint[i]);
    }
}

// Guard space around each pane holds a soft shadow. No pixels are shared with guests.
enum { PITCH=CX+12, SURFACE_WORDS=PITCH*(WM_BOTTOM-WM_TOP+12) };
typedef struct {
    U32 background[CX*CY],surfaces[WM_CAP][SURFACE_WORDS],pointer[140];
    Workspace old;
    int x,y;
    bool ready;
} DeskMemory;
_Static_assert(CX==(int)W && CY==(int)H && WM_CAP+1==MAX_LAYERS,"desktop layer layout");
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
    bool first=!m->ready;
    FrameSurface bg={m->background,CX,CY,CX};
    if(first){
        m->old=(Workspace){0};
        landscape(bg,display);
        FrameSurface arrow={m->pointer,10,14,10};
        box(arrow,0,0,10,14,0);
        cursor(arrow,0,0);
        for(unsigned i=0;i<140;i++) if(m->pointer[i]) m->pointer[i]|=0xff000000u;
    }
    const Workspace *old=&m->old;
    int active=wm_active(w),previous=wm_active(old);
    Damage d={0};
    bool controls=first || active!=previous || old->count!=w->count;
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
        if(draw) cache_window(m->surfaces[i],p,i,active==i);
    }
    if(controls){
        bars(bg,w);
        damage(&d,0,WM_BOTTOM,CX,CY-WM_BOTTOM);
    }
    if(!first && (x!=m->x || y!=m->y)){
        damage(&d,m->x,m->y,10,14);
        damage(&d,x,y,10,14);
    }
    Layer layers[MAX_LAYERS];
    unsigned n=0;
    for(int j=0;j<w->count;j++){
        int id=w->order[j];
        if(visible(w->panes+id)) layers[n++]=window_layer(m,w->panes+id,id);
    }
    layers[n++]=(Layer){m->pointer,140,x,y,10,14,10,255};
    if(!compose(m->background,back,layers,n,d,first,display,out,stats)) return false;
    m->old=*w;m->x=x;m->y=y;m->ready=true;
    return true;
}
