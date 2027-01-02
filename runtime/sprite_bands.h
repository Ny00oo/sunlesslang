// Immutable source, disjoint destination rows. Only the owner schedules waves.
#include "cpu.h"
enum { SPRITE_LANES=8, SPRITE_ROWS=64 };
typedef struct {
    Background work;
    SlsImage image;
    const char *source;
    size_t len;
    unsigned first,end;
} SpriteBand;
typedef struct {
    SpriteBand bands[SPRITE_LANES];
    unsigned count,end;
} SpriteWave;

static int sprite_cancelled(void *ctx){
    Background *w=ctx;
    return sync_load(&w->cancel)!=0;
}

static bool sprite_prepare(Background *w){
    SpriteBand *b=(SpriteBand *)w;
    return !sls_rows(b->source,b->len,b->image,b->first,b->end,sprite_cancelled,w);
}

static bool wave_running(const SpriteWave *wave){
    for(unsigned i=0;i<wave->count;i++)
        if(sync_load(&wave->bands[i].work.state)==BG_PENDING) return true;
    return false;
}

static bool wave_ok(const SpriteWave *wave){
    for(unsigned i=0;i<wave->count;i++)
        if(sync_load(&wave->bands[i].work.state)!=BG_READY) return false;
    return true;
}

static void wave_join(SpriteWave *wave,bool cancel){
    if(cancel) for(unsigned i=0;i<wave->count;i++)
        sync_store(&wave->bands[i].work.cancel,1);
    for(unsigned i=0;i<wave->count;i++) background_finish(&wave->bands[i].work,false);
}

static bool wave_start(SpriteWave *wave,SlsImage image,const char *source,size_t len,
                       unsigned first,unsigned end){
    unsigned threads=cpu_current()->threads;
    unsigned n=threads>1?threads-1:1;
    if(n>SPRITE_LANES) n=SPRITE_LANES;
    if(n>end-first) n=end-first;
    wave->count=0;
    wave->end=end;
    for(unsigned i=0;i<n;i++){
        SpriteBand *b=&wave->bands[i];
        b->image=image;
        b->source=source;
        b->len=len;
        b->first=first+(end-first)*i/n;
        b->end=first+(end-first)*(i+1)/n;
        b->work.kind=PF_LOAD;
        b->work.prepare=sprite_prepare;
        if(!background_start(&b->work)){
            wave_join(wave,true);
            return false;
        }
        wave->count++;
    }
    return true;
}
