#pragma once
#include "xhci.h"
#include "disk.h"
#include "controls.h"

/* Palette transforms run only on a selection change. */
static void colorize(FrameSurface s,int selected){
    landscape(s,(Display){.width=1024});
    if(!selected) return;
    for(int y=0;y<240;y++) for(int x=0;x<W;x++){
        U32 *p=s.pixels+y*s.stride+x;
        U32 r=*p>>16,g=(*p>>8)&255,b=*p&255;
        if(selected==1) *p=((g*3/4)<<16)|(((g+b)/2)<<8)|((r*3+b)/4);
        else *p=(((g+b)/2)<<16)|(((r*3+g)/4)<<8)|((b*3+r)/4);
    }
}

static void panel(FrameSurface s,const Controls *c,int hover,bool usb){
    box(s,0,240,W,60,0x080f21);
    box(s,0,240,W,1,0x36405e);
    for(int i=0;i<3;i++){
        int x=62+95*i;
        U32 accent=i==0?0xffad81:i==1?0x9eb7ff:0x79e8cf;
        bool pressed=c->owner && c->focus==i;
        U32 fill=pressed?accent:i==hover?0x333658:0x191f3c;
        U32 edge=c->focus==i?accent:0x384263;
        box(s,x+2,248,82,24,edge);
        box(s,x,250,86,20,edge);
        box(s,x+1,250,84,20,fill);
        box(s,x+2,249,82,22,fill);
        box(s,x+9,258,5,5,pressed?0x080f21:accent);
        if(c->selected!=i) box(s,x+10,259,3,3,fill);
        title(s,i==0?"DUSK":i==1?"NIGHT":"AURORA",x+22,257,1,8,
              pressed?0x080f21:0xffefd2);
    }
    title(s,"M17.8",6,282,1,6,0xffdc89);
    title(s,c->storage<0?"ERROR":c->storage?"SAVED":"READY",40,282,1,6,
          c->storage<0?0xff8069:0x70debf);
    title(s,"TAB  FOCUS",77,282,1,6,0xb6bfe0);
    title(s,"ENTER  SELECT",165,282,1,6,0xb6bfe0);
    title(s,"ESC  RESET",271,282,1,6,0xb6bfe0);
    title(s,usb?"USB HID":"OK",usb?344:371,282,1,7,0x70debf);
}

static void cursor(FrameSurface s,int x,int y){
    static const char shape[][11]={
        "#","##","#.#","#..#","#...#","#....#","#.....#","#......#",
        "#.......#","#....#####","#..#.#","#.# #.#","##  #.#","     #"
    };
    for(int j=0;j<14;j++) for(int i=0;shape[j][i];i++){
        char c=shape[j][i];
        if(c!=' ') dot(s,x+i,y+j,c=='#'?0x06091b:0xffffff);
    }
}

/* Update only affected logical rows. Keep cursor pixels off the scene. */
static void update_rows(Display d,FrameSurface s,int top,int bottom){
    volatile U32 *out=(volatile U32 *)SCANOUT;
    int first=(top*(int)d.height+H-1)/H;
    int end=(bottom*(int)d.height+H-1)/H;
    if(end>(int)d.height) end=(int)d.height;
    for(int y=first;y<end;y++){
        const U32 *row=s.pixels+(y*H/d.height)*W;
        for(U32 x=0;x<d.width;x++){
            U32 v=row[x*W/d.width];
            out[y*d.stride+x]=d.format?v:((v&255)<<16)|(v&0xff00)|(v>>16);
        }
    }
}
static void draw_ui(Display d,FrameSurface s,const Devices *dev,const Controls *c,
                    int old_y,int old_hover,int old_owner,int old_focus,int old_selected,bool usb){
    int hover=hit(dev->x,dev->y);
    bool changed=old_selected!=c->selected;
    if(changed) colorize(s,c->selected);
    panel(s,c,hover,usb);
    U32 save[14*10];
    for(int j=0;j<14 && dev->y+j<H;j++) for(int i=0;i<10 && dev->x+i<W;i++)
        save[j*10+i]=s.pixels[(dev->y+j)*W+dev->x+i];
    cursor(s,dev->x,dev->y);
    if(old_selected<0){
        U32 hash=0;
        require_memory(present(d,(volatile U32 *)SCANOUT,(FrameView){s.pixels,W,H,W},&hash));
        number(d.width); number(d.height); number(d.stride); number(d.format); number(hash);
        logline("");
        logline("SUNLESS:FRAME");
    }else if(changed) update_rows(d,s,0,H);
    else{
        if(old_hover!=hover || old_owner!=c->owner || old_focus!=c->focus)
            update_rows(d,s,240,H);
        if(old_y!=dev->y) update_rows(d,s,old_y,old_y+14);
        update_rows(d,s,dev->y,dev->y+14);
    }
    for(int j=0;j<14 && dev->y+j<H;j++) for(int i=0;i<10 && dev->x+i<W;i++)
        s.pixels[(dev->y+j)*W+dev->x+i]=save[j*10+i];
    __asm__ volatile("sfence":::"memory");
}

__attribute__((noreturn)) static void interactive(Display d,FrameSurface s){
    Devices dev;
    devices_reset(&dev);
    dev.x=200; dev.y=217;
    Controls c={0};
    if(!ps2_start()){logline("SUNLESS:PS2-ERROR");stop(7);}
    Host host={0};
    bus_start(&host,(const Boot *)COPY);
    Disk disk={0};
    Store saves={transfer,&disk,0,0};
    bool exists=false;
    if(disk_start(&disk)){
#ifdef TEST_SAVE
        verify_storage(&disk);
#endif
        Byte value=0;
        U32 length=0;
        Result result=load_file(saves,0,0,"sky",&value,1,&length);
        if(result==MISSING) logline("SAVE EMPTY");
        else if(result==SAVE_OK && length==1 && value<3){
            c.focus=c.selected=value;
            exists=true;
            logline("SAVE RESTORED");
            number(value);logline("");
        }else{
            disk_stop(&disk);
            logline("SAVE DAMAGED");
        }
    }else logline("SAVE OFFLINE");
    c.storage=disk.online?(int)exists:-1;
    U64 poll=0;
    if(host.active) out8(0x21,0xf8);
    draw_ui(d,s,&dev,&c,0,-1,0,0,-1,false);
#ifdef LIVE_TASK
    LAUNCH(0,spinner,64);
    out8(0x21,0xf8);
    logline("TASK BUSY");
#endif
    logline("SUNLESS:INPUT");
    for(;;){
        irq_save();
        if(host.active && CLOCK->ticks>=poll){
            poll=CLOCK->ticks+5;
            __asm__ volatile("sti":::"memory");
            bool previous=host.configured;
            service(&host);
            if(previous!=host.configured){
                draw_ui(d,s,&dev,&c,dev.y,-2,c.owner,c.focus,c.selected,host.configured);
                logline(host.configured?"HID ONLINE":"HID OFFLINE");
            }
            irq_save();
            if(!host.active && !RUN->pages) out8(0x21,0xf9);
        }
#ifdef LIVE_TASK
        bool busy=RUN->pages!=0;
        unsigned slices=RUN->tasks[0].slices;
#endif
        bool dispatched=service_tasks();
#ifdef LIVE_TASK
        if(busy && !RUN->pages){
            task_check(slices==64);
            logline("TASK REAPED");
            if(!host.active && !RUN->pages) out8(0x21,0xf9);
        }
#endif
        InputEvent e=input_next(INPUT_QUEUE,&dev,W,H);
        if(e.kind==NONE){
            if(dispatched) continue;
            __asm__ volatile("sti; hlt":::"memory");
            continue;
        }
        int old_y=dev.y-e.dy,old_hover=hit(dev.x-e.dx,old_y);
        Controls old=c;
        __asm__ volatile("sti":::"memory");
        interact(&c,&dev,e);
        if(disk.online && old.selected!=c.selected){
            Byte value=c.selected;
            if(change_file(saves,0,0,"sky",&value,1,exists?REPLACE_FILE:CREATE_ONLY)==SAVE_OK){
                exists=true;
                c.storage=1;
                logline("SAVE COMMITTED");
            }else{
                disk_stop(&disk);
                c.storage=-1;
                logline("SAVE ERROR");
            }
        }
        draw_ui(d,s,&dev,&c,old_y,old_hover,old.owner,old.focus,old.selected,host.configured);
        if(old.focus!=c.focus || old.selected!=c.selected || old.owner!=c.owner ||
           old_hover!=hit(dev.x,dev.y)){
            /* Only control state, never raw keystrokes or pointer coordinates. */
            putch('U'); putch('I'); putch(' ');
            putch('0'+c.focus); putch('0'+c.selected);
            putch(c.owner?'1':'0'); putch('0'+hit(dev.x,dev.y)+1);
            logline("");
        }
    }
}
