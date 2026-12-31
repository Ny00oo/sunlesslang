#pragma once
#include "scene.h"
#include "pages.h"

#define SCANOUT (2ULL<<40)
#ifndef STATIC_REFERENCE
#include "interactive.h"
#endif
__attribute__((noreturn)) static void video_test(const Boot *b,U32 vm_result){
    (void)vm_result;
    if(b->version==1){
        logline("SUNLESS:HEADLESS");
        stop(1);
    }
    Display d=display_info(b);
    U64 pages=display_span(d)/PAGE;
    volatile U64 *root=(volatile U64 *)ROOT;
    volatile U64 *pdpt=(volatile U64 *)VIDEO_PT;
    volatile U64 *pd=pdpt+512;
    volatile U64 *pt=pd+512;
    if(!display_valid(d) || pages>16*512 || root[SCANOUT>>39]) stop(6);
    /* Zeroed tables in kernel-owned storage. PCD+PWT, supervisor RW, NX.
       No physical aliases in the dynamic frame pool. */
    for(U64 i=0;i<pages;i++){
        if(!(i%512)) pd[i/512]=(U64)(pt+i)|3;
        pt[i]=(d.base+i*PAGE)|NOEXEC|0x1b;
    }
    pdpt[0]=(U64)pd|3;
    root[SCANOUT>>39]=VIDEO_PT|3;
    __asm__ volatile("mov %0,%%cr3"::"r"((U64)ROOT):"memory");
    Frames *f=(Frames *)STATE;
#ifdef STATIC_REFERENCE
    U32 before=f->available;
#endif
    const unsigned count=(W*H*4+PAGE-1)/PAGE;
    for(unsigned i=0;i<count;i++) require_memory(page_create(f,HEAP+i*PAGE,true)!=0);
    FrameSurface s={(U32 *)HEAP,W,H,W};
#ifndef STATIC_REFERENCE
    interactive(d,s,vm_result);
#else
    landscape(s,d);
    U32 hash=0;
    require_memory(present(d,(volatile U32 *)SCANOUT,
                           (FrameView){s.pixels,W,H,W},&hash));
    __asm__ volatile("sfence":::"memory");
    for(unsigned i=0;i<count;i++) require_memory(page_destroy(f,HEAP+i*PAGE));
    require_memory(f->available==before);
    number(d.width); number(d.height); number(d.stride); number(d.format); number(hash);
    logline("");
    logline("SUNLESS:FRAME");
    for(;;) __asm__ volatile("cli; hlt");
#endif
}
