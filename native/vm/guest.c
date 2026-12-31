#include "slb.h"
#include "../audio.h"
#include "../install.h"
#include "../scheduler.h"

/* Entered with the module length in RDI. Only the exit gate is used. */
__asm__(".section .entry,\"ax\"\n.global vm_start\nvm_start:\n"
        "call run_guest\nud2\n.previous");

__attribute__((noreturn)) void run_guest(unsigned n,unsigned mode){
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
