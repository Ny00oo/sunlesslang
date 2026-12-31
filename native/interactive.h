#pragma once
#include "xhci.h"
#ifndef DESKTOP_WM
#include "disk.h"
#endif
#include "controls.h"
#include "hal.h"
#ifdef TEST_HAL
#include "hal_contract.h"
#endif

static U64 native_time(void *ctx){
    (void)ctx;
    return monotonic_ns();
}
static bool native_wait(void *ctx,U64 deadline){
    (void)ctx;
    return wait_until_ns(deadline);
}
static void native_diagnostic(void *ctx,unsigned code){
    (void)ctx;
    number(code);
    logline("HAL");
}


#ifndef CONSOLE_RC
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

#endif
#ifdef CONSOLE_RC
#include "console.h"
#elif defined(DESKTOP_WM)
#include "desktop.h"
#else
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
    char value[11];
    unsigned pos=10;
    value[pos]=0;
    U32 result=c->vm_result;
    do{value[--pos]=(char)('0'+result%10); result/=10;}while(result);
    title(s,"VM",23,250,1,7,0xb6bfe0);
    if(pos>=3) title(s,value+pos,30-3*(10-pos),262,1,6,0x70debf);
    title(s,"M17.12",2,282,1,6,0xffdc89);
    title(s,c->storage<0?"ERROR":c->storage?"SAVED":"READY",42,282,1,6,
          c->storage<0?0xff8069:0x70debf);
    title(s,"TAB  FOCUS",77,282,1,6,0xb6bfe0);
    title(s,"ENTER  SELECT",165,282,1,6,0xb6bfe0);
    title(s,"ESC  RESET",271,282,1,6,0xb6bfe0);
    title(s,usb?"USB HID":"OK",usb?344:371,282,1,7,0x70debf);
}

static void draw_ui(Hal *hal,const Devices *dev,const Controls *c,
                    int old_y,int old_hover,int old_owner,int old_focus,int old_selected,bool usb){
    Display d=hal->display;
    FrameSurface s;
    FrameSource source=hal_source(hal);
    require_memory(source.acquire(source.context,&s));
    int hover=hit(dev->x,dev->y);
    bool changed=old_selected!=c->selected;
    if(changed) colorize(s,c->selected);
    panel(s,c,hover,usb);
    U32 save[14*10];
    for(int j=0;j<14 && dev->y+j<H;j++) for(int i=0;i<10 && dev->x+i<W;i++)
        save[j*10+i]=s.pixels[(dev->y+j)*W+dev->x+i];
    cursor(s,dev->x,dev->y);
    if(old_selected<0){
        FrameHost driver=hal_host(hal);
        require_memory(driver.present(driver.context,(FrameView){s.pixels,W,H,W}));
        U32 hash=hal->digest;
        number(d.width); number(d.height); number(d.stride); number(d.format); number(hash);
        logline("");
        logline("SUNLESS:FRAME");
    }else if(changed) hal_rows(hal,0,H);
    else{
        if(old_hover!=hover || old_owner!=c->owner || old_focus!=c->focus)
            hal_rows(hal,240,H);
        if(old_y!=dev->y) hal_rows(hal,old_y,old_y+14);
        hal_rows(hal,dev->y,dev->y+14);
    }
    for(int j=0;j<14 && dev->y+j<H;j++) for(int i=0;i<10 && dev->x+i<W;i++)
        s.pixels[(dev->y+j)*W+dev->x+i]=save[j*10+i];
    __asm__ volatile("sfence":::"memory");
}

__attribute__((noreturn)) static void interactive(Display d,FrameSurface s,U32 vm_result){
    Hal hal;
    HalServices svc={NULL,native_time,native_wait,native_diagnostic,&CLOCK->save_until};
    Controls c={.vm_result=vm_result};
    if(!ps2_start()){logline("SUNLESS:PS2-ERROR");stop(7);}
    Host host={0};
    bus_start(&host,(const Boot *)COPY);
    Disk disk={0};
    require_memory(hal_init(&hal,svc,d,(volatile U32 *)SCANOUT,s,INPUT_QUEUE,
                            (Store){transfer,&disk,0,0}));
    Devices *dev=&hal.devices;
    dev->x=200; dev->y=217;
    bool exists=false;
    if(disk_start(&disk)){
#ifdef TEST_SAVE
        verify_storage(&disk);
#endif
#ifdef TEST_HAL
        out8(0x21,0xf8);
        __asm__ volatile("sti":::"memory");
        unsigned failure=hal_contract(svc,(Store){transfer,&disk,1,1});
        irq_save();
        out8(0x21,0xf9);
        if(failure){number(failure);logline("HAL FAILED");stop(9);}
        logline("HAL VERIFIED");
#endif
        Byte value=0;
        U32 length=0;
        Result result=hal_read(&hal,"sky",&value,1,&length);
        if(result==MISSING) logline("SAVE EMPTY");
        else if(result==FS_OK && length==1 && value<3){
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
    out8(0x21,0xf8); /* The HAL clock must run with or without USB. */
    draw_ui(&hal,dev,&c,0,-1,0,0,-1,false);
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
                draw_ui(&hal,dev,&c,dev->y,-2,c.owner,c.focus,c.selected,host.configured);
                logline(host.configured?"HID ONLINE":"HID OFFLINE");
            }
            irq_save();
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
        }
#endif
        require_memory(hal_pump(&hal));
        InputEvent e=hal.event;
        if(e.kind==NONE){
            if(dispatched) continue;
            __asm__ volatile("sti; hlt":::"memory");
            continue;
        }
        int old_y=dev->y-e.dy,old_hover=hit(dev->x-e.dx,old_y);
        Controls old=c;
        __asm__ volatile("sti":::"memory");
        interact(&c,dev,e);
        if(CLOCK->cue){
            U64 flags=irq_save();
            if(e.kind==DOWN && e.key==KEY_ESC) speaker_stop();
            else if(old.selected!=c.selected) speaker_start(CLOCK->cue);
            irq_restore(flags);
        }
        if(disk.online && old.selected!=c.selected){
            Byte value=c.selected;
            if(hal_write(&hal,"sky",&value,1,exists?REPLACE_FILE:CREATE_ONLY)==FS_OK){
                exists=true;
                c.storage=1;
                logline("SAVE COMMITTED");
            }else{
                disk_stop(&disk);
                c.storage=-1;
                logline("SAVE ERROR");
            }
        }
        draw_ui(&hal,dev,&c,old_y,old_hover,old.owner,old.focus,old.selected,host.configured);
        if(old.focus!=c.focus || old.selected!=c.selected || old.owner!=c.owner ||
           old_hover!=hit(dev->x,dev->y)){
            /* Only control state, never raw keystrokes or pointer coordinates. */
            putch('U'); putch('I'); putch(' ');
            putch('0'+c.focus); putch('0'+c.selected);
            putch(c.owner?'1':'0'); putch('0'+hit(dev->x,dev->y)+1);
            logline("");
        }
    }
}
#endif
