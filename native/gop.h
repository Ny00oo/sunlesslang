#pragma once
/* UEFI x64 Graphics Output Protocol. Firmware allocations are released
   before the last GetMemoryMap, including rejected mode descriptions. */
typedef struct { U32 version,width,height,format,masks[4],stride; } ModeInfo;
typedef struct { U32 count,current; ModeInfo *info; U64 size,base,bytes; } Mode;
typedef struct Gop Gop;
struct Gop {
    U64 (*query)(Gop *,U32,U64 *,ModeInfo **);
    U64 (*set)(Gop *,U32);
    void *blt;
    Mode *mode;
};
_Static_assert(offsetof(Services,locate)==320 && offsetof(Services,release)==72,"EFI services");
static Display video;

static void select_video(Services *bs){
    static const U32 guid[]={0x9042a9de,0x4a3823dc,0xde7afb96,0x6a5180d0};
    Gop *g=NULL;
    U64 status=bs->locate(guid,NULL,(void **)&g);
    if(status==0x800000000000000eULL) return; /* EFI_NOT_FOUND: serial only */
    if(status || !g || !g->mode || g->mode->count>4096) fail();
#ifdef SMALL_MODE
    const U32 width=800,height=600;
#else
    const U32 width=1024,height=768;
#endif
    for(U32 i=0;i<g->mode->count;i++){
        ModeInfo *info=NULL;
        U64 size=0;
        if(g->query(g,i,&size,&info)) continue;
        if(!info) fail();
        bool match=size>=sizeof *info && info->width==width && info->height==height &&
                   info->format<=1 && info->stride>=width;
        if(bs->release(info)) fail();
        if(!match || g->set(g,i)) continue;
        Mode *m=g->mode;
        if(!m || !m->info || m->size<sizeof(ModeInfo)) fail();
        video=(Display){m->base,m->bytes,m->info->width,m->info->height,
                        m->info->stride,m->info->format};
        if(!display_valid(video) || video.width!=width || video.height!=height ||
           video.base+display_span(video)>(1ULL<<phys_bits)) fail();
        return;
    }
    fail();
}
