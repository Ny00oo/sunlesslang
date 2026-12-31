#pragma once
#include "wm.h"

_Static_assert(W==WM_WIDTH && H==300,"desktop dimensions");
static const char *const wm_names[]={"ORBIT","RIDGE","SWATCH","PULSE"};
static const U32 wm_tint[]={0x82eed3,0xffbd89,0xc3a3ff,0x89c7ff};

/* One isolated transition. Only checked data is copied back from Ring 3. */
static bool desktop_event(Workspace *w,InputEvent e,const Devices *dev){
    U64 flags=irq_save();
    spawn(0,vm_code,vm_code+sizeof vm_code,32);
    Task *t=RUN->tasks;
    WMRequest *q=(WMRequest *)(arena(0)+8*PAGE);
    *q=(WMRequest){*w,e,dev->x,dev->y,dev->held[42]||dev->held[54],dev->held[56]||dev->held[184]};
    t->cpu.si=3;
    run_user(RUN,t);
    bool ok=t->cpu.vector==128 && t->cpu.ax==ABI && t->cpu.bx==EXIT_TASK &&
            !t->cpu.dx && wm_valid(&q->state);
    if(ok) *w=q->state;
    reap(0);
    task_check(!RUN->pages);
    out8(0x21,0xf8);
    irq_restore(flags);
    return ok;
}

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
    int x=r.x,y=r.y,right=x+r.w,bottom=y+r.h;
    U32 ink=0x10152d,accent=active?wm_tint[id]:0x536181;
    U32 text=active?ink:0xe4e8ff;
    box(s,x+3,y+4,r.w,r.h,0x080c1c);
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
static void desktop_draw(Hal *h,const Workspace *w){
    FrameSurface s=h->surface;
    landscape(s,h->display);
    int active=wm_active(w);
    for(int j=0;j<w->count;j++){
        int id=w->order[j];
        if(!w->panes[id].hidden) pane_draw(s,w->panes+id,id,id==active);
    }
    box(s,0,0,W,WM_TOP,0x090f21);
    title(s,"SUNLESS   M18.0",7,6,1,6,0xffdda3);
    title(s,"TAB FOCUS   F2 NEW   F3 MIN   F4 MAX   F5 CLOSE",112,6,1,6,0xc2cbe6);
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
    cursor(s,h->devices.x,h->devices.y);
    hal_rows(h,0,H);
    __asm__ volatile("sfence":::"memory");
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
    Hal h;
    Workspace w={0};
    wm_open(&w);wm_open(&w);
    if(!ps2_start()) stop(7);
    Host host={0};
    bus_start(&host,(const Boot *)COPY);
    HalServices svc={NULL,native_time,native_wait,native_diagnostic,&CLOCK->save_until};
    require_memory(hal_init(&h,svc,d,(volatile U32 *)SCANOUT,s,INPUT_QUEUE,(Store){0}));
    h.devices.x=148;h.devices.y=188;
    out8(0x21,0xf8);
    __asm__ volatile("sti":::"memory");
    desktop_draw(&h,&w);
    U64 poll=0;
    for(;;){
        irq_save();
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
        if(!desktop_event(&w,e,&h.devices)){
            wm_cancel(&w);
            logline("DESKTOP REJECT");
        }
        desktop_draw(&h,&w);
    }
}
