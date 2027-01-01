#include "slb.h"
#ifdef DESKTOP_WM
#include "../apps.h"
#include "../app_pixels.h"

__attribute__((noreturn)) static void app_loop(void){
    AppFrame *f=(AppFrame *)USER_DATA;
    U64 sequence=0;
    for(;;){
        if(f->render) app_pixels((U32 *)USER_WORK,f->width,f->width,f->height,f->id,f->change);
        f->sequence=++sequence;
        U64 result=ABI;
        __asm__ volatile("int $128":"+a"(result):"b"(YIELD_TASK),"D"(f->handle):"memory");
    }
}
#endif
#include "../audio.h"
#include "../install.h"
#include "../scheduler.h"

/* Entered with the module length in RDI. Only the exit gate is used. */
__asm__(".section .entry,\"ax\"\n.global vm_start\nvm_start:\n"
        "call run_guest\nud2\n.previous");

__attribute__((noreturn)) void run_guest(unsigned n,unsigned mode){
#ifdef DESKTOP_WM
    if(mode==5){
        unsigned status=validate_module((Machine *)(USER_WORK+PAGE),(const Byte *)USER_WORK,n);
        __asm__ volatile("int $128; ud2"::"a"(ABI),"b"(EXIT_TASK),"d"(status),"c"(0):"memory");
        __builtin_unreachable();
    }
    if(mode==4) app_loop();
    if(mode==3){
        WMRequest *q=(WMRequest *)USER_DATA;
        wm_step(q);
        __asm__ volatile("int $128; ud2"::"a"(ABI),"b"(EXIT_TASK),"d"(0):"memory");
        __builtin_unreachable();
    }
#endif
#ifdef CONSOLE_RC
    if(mode==255) __asm__ volatile("ud2"); /* disposable recovery probe */
    if(mode>=4 && mode<=11){
        Machine *game=(Machine *)(USER_WORK+PAGE);
        unsigned error=execute_entry(game,(const uint8_t *)USER_WORK,n,mode-2);
        __asm__ volatile("int $128; ud2"::"a"(ABI),"b"(EXIT_TASK),"d"(error),
                         "c"((U32)game->result),"S"(game->steps):"memory");
        __builtin_unreachable();
    }
#endif
    if(mode){
        U32 cue=mode==2?install_plan((const Byte *)USER_WORK,n):sound_decode((const Byte *)USER_WORK,n);
        __asm__ volatile("int $128; ud2"::"a"(ABI),"b"(EXIT_TASK),"d"(!cue),
                         "c"(cue),"S"(0):"memory");
        __builtin_unreachable();
    }
    Machine *m=(Machine *)(USER_WORK+PAGE);
    unsigned status=execute_module(m,(const uint8_t *)USER_WORK,n);
    __asm__ volatile("int $128; ud2"::"a"(ABI),"b"(EXIT_TASK),"d"(status),
                     "c"((uint32_t)m->result),"S"(m->steps):"memory");
    __builtin_unreachable();
}
