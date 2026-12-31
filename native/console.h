#pragma once
#include "console_policy.h"

enum { HOME, APPROVE, PLAY, WRONG, SAVED, TIME_UP, LIMITED, RECOVER, OFFLINE, LOCKED };
typedef struct {
    Progress p;
    unsigned screen,profile,answer,input,count,failures;
    U64 until;
    bool exists,probe;
    Byte pin[4];
} Console;

static bool load_progress(Hal *h,Console *c){
    h->storage.profile=c->profile;
    U32 length=0;
    Result r=hal_read(h,"quest",(Byte *)&c->p,sizeof c->p,&length);
    c->exists=r!=MISSING;
    if(!c->exists){
        c->p=(Progress){1,c->profile,0,0};
        return true;
    }
    return r==FS_OK && length==sizeof c->p && valid_progress(c->p,c->profile);
}
static bool persist(Hal *h,Console *c){
    Result r=hal_write(h,"quest",(Byte *)&c->p,sizeof c->p,c->exists?REPLACE_FILE:CREATE_ONLY);
    if(r!=FS_OK) return false;
    c->exists=true;
    return true;
}
static void question(Console *c){
    U64 flags=irq_save();
    unsigned answer=run_task(false,NULL,c->probe?255:factor(c->p)+2);
    out8(0x21,0xf8);
    irq_restore(flags);
    c->probe=false;
    c->answer=answer;
    c->screen=answer && answer<=81?PLAY:RECOVER;
}
static void console_key(Console *c,Hal *h,unsigned key,U64 now){
    if(c->screen==OFFLINE || c->screen==LOCKED) return;
    if(key==KEY_ESC){
        c->screen=HOME;
        c->input=c->count=0;
        return;
    }
    if(c->screen==HOME){
        if(key==KEY_TAB || key==KEY_LEFT || key==KEY_RIGHT){
            c->profile^=1;
            if(!load_progress(h,c)) c->screen=OFFLINE;
        }else if(key==KEY_ENTER) c->screen=c->p.rounds==MAX_ROUNDS?LIMITED:APPROVE;
        return;
    }
    if(c->screen==APPROVE || c->screen==PLAY || c->screen==WRONG){
        bool pin=c->screen==APPROVE;
        unsigned d=digit(key);
        if(d<10 && c->count<(pin?4u:2u)){
            c->input=c->input*10+d;
            c->count++;
            return;
        }
        if(key==14 && c->count){c->count--;c->input/=10;return;}
        if(key!=KEY_ENTER || !c->count) return;
        unsigned value=c->input,n=c->count;
        c->input=c->count=0;
        if(pin){
            unsigned secret=0;
            for(unsigned i=0;i<4;i++) secret=secret*10+c->pin[i];
            if(n!=4 || value!=secret){
                if(++c->failures>=3) c->screen=LOCKED;
                logline("CONSOLE DENIED");
                return;
            }
            c->failures=0;
            /* Both alternating SaveFS slots must carry the debit. */
            if(!charge(&c->p,c->profile) || !persist(h,c) || !persist(h,c)){
                c->screen=OFFLINE;
                return;
            }
            c->until=now+ROUND_TICKS;
        }else{
            if(now>=c->until){c->screen=TIME_UP;return;}
            if(value!=c->answer){c->screen=WRONG;return;}
            if(c->p.score<255) c->p.score++;
            if(!persist(h,c)){c->screen=OFFLINE;return;}
            c->screen=SAVED;
            return;
        }
        question(c);
    }else if(c->screen==SAVED && key==KEY_ENTER){
        if(now<c->until) question(c);
        else c->screen=TIME_UP;
    }else if(key==KEY_ENTER) c->screen=HOME;
}

static void digits(FrameSurface s,unsigned n,int x,int y,int scale,U32 color){
    char buf[11];
    unsigned i=10;
    buf[i]=0;
    do{buf[--i]='0'+n%10;n/=10;}while(n);
    title(s,buf+i,x,y,scale,6*scale,color);
}
static void console_draw(Hal *h,const Console *c){
    FrameSurface s=h->surface;
    const U32 gold=0xffd18a,mint=0x75f0d7,ink=0x10162f,white=0xfff1de;
    static const char *const labels[]={"HOME","APPROVE","PLAY","WRONG","SAVED","TIME","LIMIT","RECOVER","OFFLINE","LOCKED"};
    landscape(s,h->display);
    box(s,0,0,W,17,0x080f21);
    title(s,"CONSOLE   M17.13 RC",10,5,1,6,gold);
    title(s,"OFFLINE",348,5,1,6,mint);
    box(s,0,196,W,104,ink);
    box(s,0,196,W,1,0x6a587c);
    title(s,c->profile?"NOVA":"LUNA",16,208,2,13,mint);
    title(s,"STARS",16,233,1,7,white);
    digits(s,c->p.score,60,233,1,gold);
    title(s,"ROUNDS LEFT",16,250,1,6,white);
    digits(s,valid_progress(c->p,c->profile)?MAX_ROUNDS-c->p.rounds:0,89,250,1,gold);
    box(s,111,208,1,53,0x414666);
    unsigned page=c->screen;
    if(page==HOME){
        title(s,"SQUARE QUEST",131,209,2,14,white);
        title(s,"30 SECOND CHALLENGE",132,237,1,7,gold);
        box(s,327,210,55,36,mint);
        title(s,"PLAY",341,225,1,7,ink);
    }else if(page==APPROVE){
        title(s,"PARENT PIN",131,209,2,14,gold);
        for(unsigned j=0;j<4;j++) box(s,133+j*15,236,10,7,j<c->count?mint:0x505878);
        if(c->failures) title(s,"TRY AGAIN",212,236,1,7,0xff918a);
    }else if(page==PLAY || page==WRONG){
        digits(s,factor(c->p),132,212,3,white);
        title(s,"X",160,212,3,18,gold);
        digits(s,factor(c->p),190,212,3,white);
        box(s,219,218,14,2,mint);box(s,219,225,14,2,mint);
        if(c->count) digits(s,c->input,246,212,3,mint);
        else box(s,246,231,32,2,mint);
        title(s,page==WRONG?"TRY AGAIN":"TYPE THE ANSWER",132,247,1,7,gold);
    }else{
        const char *msg=page==SAVED?"STAR SAVED":page==RECOVER?"GAME STOPPED":
            page==TIME_UP?"TIME UP":page==LIMITED?"LIMIT REACHED":
            page==LOCKED?"PIN LOCKED":"SAVE ERROR";
        title(s,msg,131,209,2,14,page==SAVED?mint:gold);
        title(s,page==SAVED?"ENTER  NEXT QUESTION":page==RECOVER?"SAFE TO RETURN":
              page==LOCKED || page==OFFLINE?"SESSION BLOCKED":"SESSION ENDED",132,238,1,7,white);
    }
    box(s,0,272,W,28,0x080f21);
    title(s,page==HOME?"TAB  PROFILE       ENTER  START":page==OFFLINE || page==LOCKED?
          "RESTART REQUIRED":"ENTER  CONFIRM       ESC  HOME",16,282,1,7,white);
    if(page==SAVED || page==PLAY || page==WRONG){
        U64 now=CLOCK->ticks;
        digits(s,now<c->until?(unsigned)(c->until-now+99)/100:0,344,282,1,mint);
        title(s,"SEC",362,282,1,7,mint);
    }
    hal_rows(h,0,H);
    __asm__ volatile("sfence":::"memory");
    logline(labels[page]);
    number(c->profile);number(c->p.rounds);number(c->p.score);logline("");
}

__attribute__((noreturn)) static void interactive(Display d,FrameSurface s,U32 vm_result){
    (void)vm_result;
    Hal h;
    Disk disk={0};
    Console c={0};
    unsigned size=0;
    Byte probe=0;
    c.probe=vm_external(&probe,&size,"opt/sunless/err",1) && size==1 && probe==1;
    bool allowed=vm_external(c.pin,&size,"opt/sunless/pin",4) && size==4;
    for(unsigned i=0;i<4;i++) if(c.pin[i]>9) allowed=false;
    if(!ps2_start()) stop(7);
    Host host={0};
    bus_start(&host,(const Boot *)COPY);
    HalServices svc={NULL,native_time,native_wait,native_diagnostic,&CLOCK->save_until};
    require_memory(hal_init(&h,svc,d,(volatile U32 *)SCANOUT,s,INPUT_QUEUE,
                            (Store){transfer,&disk,0,1}));
    if(!disk_start(&disk) || !load_progress(&h,&c)) c.screen=OFFLINE;
    if(!allowed) c.screen=LOCKED;
    out8(0x21,0xf8);
    __asm__ volatile("sti":::"memory");
    console_draw(&h,&c);
    logline("CONSOLE READY");
    U64 last=0,poll=0;
    for(;;){
        irq_save();
        U64 now=CLOCK->ticks;
        if(host.active && now>=poll){
            poll=now+5;
            __asm__ volatile("sti":::"memory");
            service(&host);
            irq_save();
        }
        require_memory(hal_pump(&h));
        InputEvent e=h.event;
        bool playing=c.screen==PLAY || c.screen==SAVED || c.screen==WRONG;
        if(e.kind==NONE && (!playing || (now<c.until && now/100==last))){
            __asm__ volatile("sti; hlt":::"memory");
            continue;
        }
        __asm__ volatile("sti":::"memory");
        if(playing && now>=c.until){
            c.screen=TIME_UP;
            c.count=c.input=0;
        }else if(e.kind==DOWN) console_key(&c,&h,e.key,now);
        else if(e.kind==RESET){c.count=c.input=0;}
        else if(!playing || now/100==last) continue;
        last=now/100;
        console_draw(&h,&c);
    }
}
