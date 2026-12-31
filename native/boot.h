/* SUNBOOT v1/v2, little-endian x86-64. All addresses below belong to the VM. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef uint64_t U64;
typedef uint32_t U32;
typedef uint8_t Byte;
#ifdef DESKTOP_WM
#define TASK_SLOTS 5
#define KERNEL_PAGES 20
#else
#define TASK_SLOTS 3
#define KERNEL_PAGES 16
#endif
enum {
    PAGE = 4096, BASE = 0x2000000, INFO = BASE + KERNEL_PAGES*PAGE,
    STACK = INFO + 25*PAGE, TOP = STACK + 8*PAGE, TABLES = TOP,
    COPY = TABLES + 12*PAGE, STATE = COPY + 25*PAGE,
    /* The loader uses at most seven table pages. Last four are kernel-owned. */
    ROOT = TABLES + 8*PAGE, LEAVES = ROOT + 3*PAGE,
    VIDEO_PT = STATE + 160*PAGE, INPUT_BASE = VIDEO_PT + 18*PAGE, USB_PT = INPUT_BASE + PAGE,
    DMA = USB_PT + PAGE, DISK_BASE = DMA + 10*PAGE, RUN_STATE = DISK_BASE + 4*PAGE,
    TASK_POOL = RUN_STATE + PAGE, TRAPS = TASK_POOL + TASK_SLOTS*20*PAGE, IDT = TRAPS + PAGE, CLOCK_BASE = TRAPS + 2*PAGE,
    END = TRAPS + 9*PAGE,
    WINDOW = BASE + 511*PAGE, MAX_ROWS = 4096
};
enum { RESERVED, FREE, CODE, RODATA, DATA, STACK_MEM, INFO_MEM, PAGES, ACPI, DISPLAY };
#define LIMIT (1ULL << 47)
#define MAGIC 0x00544f4f424e5553ULL

typedef struct { U64 base, length; U32 type, flags; } Row;
typedef struct {
    U64 magic;
    uint16_t version, header;
    U32 size, count, stride;
    U64 base, entry, top, rsdp, flags;
    Row rows[MAX_ROWS];
    Byte extra[32]; /* v2 trailer follows the last populated row */
} Boot;
_Static_assert(offsetof(Boot, rows)==64 && sizeof(Row)==24 && sizeof(Boot)==98400,
               "SUNBOOT layout");
_Static_assert(sizeof(Boot)<=STACK-INFO, "handoff pages");

static inline void out8(uint16_t port, Byte value){
    __asm__ volatile("outb %0,%1" :: "a"(value),"Nd"(port));
}
static inline void putch(Byte c){
    for(unsigned n=0;n<100000;n++){
        Byte status;
        __asm__ volatile("inb %1,%0" : "=a"(status) : "Nd"((uint16_t)0x3fd));
        if(status&32){out8(0x3f8,c);break;}
    }
}
static inline void logline(const char *s){
    while(*s) putch(*s++);
    putch('\r'); putch('\n');
}
__attribute__((noreturn)) static inline void stop(unsigned value){
    /* Optional QEMU isa-debug-exit. If absent, stay halted. */
    __asm__ volatile("cli; outl %0,$0xf4" :: "a"(value));
    for(;;) __asm__ volatile("hlt");
}
