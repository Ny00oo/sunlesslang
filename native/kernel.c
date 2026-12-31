#include "check.h"
#include "memory.h"
#include "time_test.h"
#include "process.h"
#include "vm/launch.h"
#include "../runtime/watchdog.h"

/* Single active codec operation on the bootstrap CPU. Fail closed without a lease. */
const char *watch_poll(void){
    return CLOCK->save_until>monotonic_ns()?NULL:"SL-R007";
}
#include "video.h"
#if !defined(STATIC_REFERENCE) && !defined(CONSOLE_RC) && !defined(DESKTOP_WM)
#include "installer.h"
#endif

__asm__(".section .entry,\"ax\"\n"
        ".global start\nstart:\n"
        "mov %rsp,%rsi\n"
        "call kernel\n"
        "ud2\n.previous");

/* Only follow pointers within the statically reserved bootstrap tables. */
static bool mapped(U64 address,bool writable,bool nx){
    U64 table=TABLES;
    for(int shift=39;shift>=12;shift-=9){
        U64 e=((const volatile U64 *)table)[(address>>shift)&511];
        if(!(e&1) || (e&4)) return false;
        U64 page=e&0x000ffffffffff000ULL;
        if(shift==12) return page==address && !!(e&2)==writable && !!(e>>63)==nx;
        if((e&128) || !(e&2) || (e>>63) || page<TABLES || page>=COPY) return false;
        table=page;
    }
    return false;
}

static bool valid(const Boot *source, U64 sp){
    U64 cr3,cr0,flags;
    __asm__ volatile("mov %%cr3,%0; mov %%cr0,%1; pushfq; pop %2"
                     :"=r"(cr3),"=r"(cr0),"=r"(flags));
    if((U64)source!=INFO || sp!=TOP || cr3!=TABLES || !(cr0&(1ULL<<16)) ||
       (flags&0x600) || !mapped(BASE,false,false)) return false;
    for(U64 a=INFO;a<END;a+=PAGE)
        if(!mapped(a,a>=STACK,true)) return false;
    U32 size=source->size;
    if(size<64 || size>sizeof(Boot)) return false;
    for(U32 i=0;i<size;i++) ((volatile Byte *)COPY)[i]=((const Byte *)source)[i];
    const Boot *b=(const Boot *)COPY;
    if(!valid_layout(b,size)) return false;
    for(U32 i=0;i<b->count;i++){
        Row r=b->rows[i];
        if(r.type!=CODE && r.type!=RODATA) continue;
        for(U64 a=r.base;a<r.base+r.length;a+=PAGE)
            if(!mapped(a,false,r.type==RODATA)) return false;
    }
    return true;
}

__attribute__((noreturn)) void kernel(const Boot *b, U64 sp){
    if(!valid(b,sp)){
        logline("SUNLESS:ERROR");
        stop(2);
    }
    /* Export the checked snapshot for the independent M17.0 host decoder. */
    b=(const Boot *)COPY;
    const Byte *p=(const Byte *)b;
    const char *hex="0123456789abcdef";
    for(U32 i=0;i<b->size;i++){
        putch(hex[p[i]>>4]);
        putch(hex[p[i]&15]);
    }
    logline("");
    logline("SUNLESS:KERNEL");
    memory_test(b);
    time_test();
    process_test();
#if !defined(STATIC_REFERENCE) && !defined(CONSOLE_RC) && !defined(DESKTOP_WM)
    install_if_requested();
#endif
    U32 cue=launch_guest(true,NULL);
    Byte mode=0;
    unsigned length=0;
    bool test=vm_external(&mode,&length,"opt/sunless/chk",1) && length==1;
    if(cue && speaker_start(cue)){
        U64 start=CLOCK->ticks;
        out8(0x21,0xfe);
        while(CLOCK->sound_end){
            __asm__ volatile("sti; hlt; cli":::"memory");
            if(test && mode && CLOCK->ticks-start>=5) speaker_stop();
        }
        task_check(!(in8(0x61)&3));
        logline("SFX STOP");
        number(CLOCK->ticks-start);logline("");
        if(test){
            task_check(speaker_start(cue));
            speaker_stop();
            task_check(!CLOCK->sound_end && !(in8(0x61)&3));
            while(CLOCK->ticks-start<70) __asm__ volatile("sti; hlt; cli":::"memory");
        }else CLOCK->cue=cue;
        out8(0x21,255);
    }else logline("SFX SILENT");
    if(test) stop(1);
    video_test(b,launch_guest(false,NULL));
}
