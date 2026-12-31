#define DESKTOP_WM
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../native/desktop_layers.h"

enum { PW=613, PH=401, STRIDE=627 };
static DeskMemory cache,ref;
static U32 back[CX*CY],physical[STRIDE*PH],expected[STRIDE*PH],full[CX*CY];
static Display screen={.base=0x10000000,.bytes=sizeof physical,.width=PW,.height=PH,.stride=STRIDE};

/* Independent, bottom-up full repaint, without tile selection or cover culling. */
static void overlay(const U32 *pixels,int pitch,int x,int y,int width,int height,
                    unsigned opacity,int top,int bottom){
    for(int j=0;j<height;j++) for(int i=0;i<width;i++){
        int dx=x+i,dy=y+j;
        if(dx<0 || dx>=CX || dy<top || dy>=bottom) continue;
        U32 color=pixels[j*pitch+i],before=full[dy*CX+dx],after=0;
        int a=((color>>24)*opacity+127)/255;
        for(int k=0;k<24;k+=8){
            int src=(color>>k)&255,dst=(before>>k)&255;
            after|=(U32)((255*dst+(src-dst)*a+127)/255)<<k;
        }
        full[dy*CX+dx]=after;
    }
}
static void compare(WMRequest *q){
    const Workspace *w=&q->state;
    PaintStats stats;
    assert(desktop_paint(&cache,w,q->x,q->y,back,screen,physical,&stats));
    FrameSurface base={full,CX,CY,CX};
    landscape(base,screen);
    bars(base,w);
    for(int n=0;n<w->count;n++){
        int id=w->order[n];
        const Pane *p=w->panes+id;
        if(p->hidden) continue;
        Bounds r=wm_rect(p);
        cache_window(ref.surfaces[id],p,id,id==wm_active(w));
        overlay(ref.surfaces[id],PITCH,r.x-6,r.y-4,r.w+12,r.h+12,255-51*p->fade,WM_TOP,WM_BOTTOM);
    }
    if(w->menu){
        launcher(ref.menu,w);
        overlay(ref.menu,MENU_W,MENU_X,MENU_Y,MENU_W,MENU_H,255,0,CY);
    }
    cursor(base,q->x,q->y);
    assert(!memcmp(full,back,sizeof back));
    U32 hash;
    assert(present(screen,expected,(FrameView){full,CX,CY,CX},&hash));
    assert(!memcmp(physical,expected,sizeof expected));
    assert(desktop_paint(&cache,w,q->x,q->y,back,screen,physical,&stats));
    assert(!stats.tiles && !stats.changed && !stats.writes);
}

static U32 seed=15;
static U32 sample(void){
    seed=1664525u*seed+1013904223u;
    return seed>>8;
}

int main(void){
    U32 sample_pixel=0x80ff0000;
    Layer l={&sample_pixel,1,1,1,1,1,1,255};
    assert(compose_pixel(&l,1,1,1,0x0000ff)==0x80007f);
    assert(compose_pixel(&l,1,0,1,0x123456)==0x123456);
    l.opacity=0;
    assert(compose_pixel(&l,1,1,1,42)==42);
    l.opacity=256;
    assert(!layer_valid(l));
    l.opacity=255;l.capacity=0;
    PaintStats stats;
    Damage dirty={0};
    damage(&dirty,INT32_MIN,INT32_MIN,INT32_MAX,INT32_MAX);
    assert(!dirty.row[0]);
    physical[0]=42;
    assert(!compose(full,back,&l,1,dirty,true,screen,physical,&stats) && physical[0]==42);
    assert(!compose(full,back,&l,MAX_LAYERS+1,dirty,true,screen,physical,&stats));
    l.capacity=1;l.stride=INT32_MAX;
    assert(!layer_valid(l));
    for(unsigned format=0;format<2;format++){
        screen.format=format;
        memset(physical,0xab,sizeof physical);
        memset(expected,0xab,sizeof expected);
        cache.ready=false;
        WMRequest q={0};
        for(int n=0;n<WM_CAP;n++) wm_open(&q.state);
        compare(&q);
        for(int i=0;i<200;i++){
            Workspace *w=&q.state;
            q.x=sample()%CX;q.y=sample()%CY;
            if(i%10==0){q.x=399;q.y=299;}
            int id=wm_active(w);
            if(id<0 || i%9==0) wm_open(w);
            else if(i%7==0) wm_adjust(&w->panes[id],w->panes[id].rect,
                                     (int)(sample()%400)-200,(int)(sample()%300)-150,i%2);
            else{
                static const int keys[]={59,65,0xd0,KEY_ESC,60,KEY_TAB,61,62,63,64,64,KEY_ENTER,KEY_LEFT,KEY_RIGHT};
                q.event=(InputEvent){.kind=DOWN,.key=keys[sample()%14]};
                q.shift=sample()%2;
                wm_step(&q);
            }
            compare(&q);
        }
    }
    Workspace empty={0};
    PaintStats paint;
    cache.settings=(Settings){.open=true,.dirty=true,.redraw=true};
    cache.settings.current.v[WALL]=2;
    cache.settings.current.v[POINTER_SIZE]=1;
    cache.settings.current.v[POINTER_COLOR]=2;
    assert(desktop_paint(&cache,&empty,399,299,back,screen,physical,&paint));
    assert(back[299*CX+399]==0x06091b);
    assert(desktop_paint(&cache,&empty,10,60,back,screen,physical,&paint));
    assert(back[299*CX+399]==0x090f21 && back[64*CX+12]==0xffcf99);
    assert(back[60*CX+50]==0x111931);
    cache.settings.current.v[WALL]=255;
    assert(!desktop_paint(&cache,&empty,10,60,back,screen,physical,&paint));
    printf("402 full comparisons OK, %zu cache bytes, RGB/BGR, clipping and padding OK\n",sizeof cache);
}
