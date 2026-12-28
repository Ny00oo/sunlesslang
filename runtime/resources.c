#include "resources.h"
#include "watchdog.h"
#include "raster2d.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY)
#include "winhost.h"
#define RESOURCE_GRAPHICS
#endif

enum { SLOTS=256, MAX_BYTES=16*1024*1024, MAX_ITEM=8*1024*1024, MAX_FACES=65536 };
typedef enum { TEXTURE, MESH, UV_MESH } ResourceKind;
typedef struct {
    int handle,refs;
    ResourceKind kind;
    int width,height; // mesh: triangle count and bytes per triangle
    int32_t lo[3],hi[3];
    Value buffer; // one retained immutable Bytes, already charged to VM heap
} Resource;
static Resource slots[SLOTS];
static int used,limit;
static uint32_t serial;
static unsigned active;

static int capacity(void){
    if(limit) return limit;
    size_t max=heap_limit<MAX_BYTES?heap_limit:MAX_BYTES;
    const char *s=getenv("SUNLESS_RESOURCE_BYTES");
    if(s&&*s){
        size_t n=0;
        for(;*s;s++){
            if(*s<'0'||*s>'9'||n>MAX_BYTES/10) return 0;
            n=n*10+(unsigned)(*s-'0');
        }
        if(n<max) max=n;
    }
    limit=(int)max;
    return limit;
}

static const unsigned char *payload(Value v){
    return (const unsigned char *)(v.obj+1);
}
static size_t length(Value v){return v.obj->bytes-sizeof(Object);}

static Resource *resource_lookup(int handle){
    if(handle>0) for(unsigned i=0;i<SLOTS;i++)
        if(slots[i].handle==handle) return &slots[i];
    return NULL;
}
static void discard(Resource *item){
    used-=(int)length(item->buffer);
    drop(item->buffer);
    *item=(Resource){0};
    active--;
}
void resource_clear(void){
    if(active) for(unsigned i=0;i<SLOTS;i++) if(slots[i].handle) discard(&slots[i]);
    limit=0;
    // Never recycle a numeric handle, including after cancellation or a new VM.
}

static int32_t word(const unsigned char *p){
    uint32_t n=p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
    return n<=INT32_MAX?(int32_t)n:-1-(int32_t)(UINT32_MAX-n);
}

// Precompute translation bounds once so a bad offset cannot draw a partial mesh.
static bool bounds(Resource *item){
    const unsigned char *p=payload(item->buffer);
    int stride=item->kind==MESH?12:20;
    for(int k=0;k<3;k++) item->lo[k]=item->hi[k]=word(p+4*k);
    for(int i=0;i<item->width;i++,p+=item->height){
        if(!(i%256)&&watch_poll()) return false;
        for(int v=0;v<3;v++) for(int k=0;k<3;k++){
            int32_t x=word(p+v*stride+4*k);
            if(x<item->lo[k]) item->lo[k]=x;
            if(x>item->hi[k]) item->hi[k]=x;
        }
    }
    return true;
}

static int acquire(Resource item){
    size_t n=length(item.buffer);
    int max=capacity();
    if(!n||n>MAX_ITEM||n>(size_t)max) return 0;
    Resource *empty=NULL;
    for(unsigned i=0;i<SLOTS;i++){
        Resource *r=&slots[i];
        if(!r->handle){if(!empty) empty=r;continue;}
        if(r->kind!=item.kind||r->width!=item.width||r->height!=item.height) continue;
        if(r->buffer.obj!=item.buffer.obj){
            size_t pos=0;
            while(pos<n){
                if(watch_poll()) return 0;
                size_t chunk=n-pos>WATCH_CHUNK?WATCH_CHUNK:n-pos;
                if(memcmp(payload(r->buffer)+pos,payload(item.buffer)+pos,chunk)) break;
                pos+=chunk;
            }
            if(pos!=n) continue;
        }
        if(r->refs==INT_MAX) return 0;
        r->refs++;
        return r->handle;
    }
    if(!empty||n>(size_t)(max-used)||serial>=INT32_MAX) return 0;
    if(item.kind!=TEXTURE&&!bounds(&item)) return 0;
    item.buffer=hold(item.buffer);
    item.handle=(int)++serial;
    item.refs=1;
    *empty=item;
    used+=(int)n;
    active++;
    return item.handle;
}

#ifdef RESOURCE_GRAPHICS
static bool draw_mesh(Resource *mesh,const Value *args){
    if(!mesh||mesh->kind==TEXTURE) return false;
    Resource *tex=resource_lookup((int)args[1].i);
    if(mesh->kind==UV_MESH?(!tex||tex->kind!=TEXTURE):args[1].i!=0) return false;
    for(int k=0;k<3;k++){
        int64_t d=args[2+k].i;
        if(mesh->lo[k]+d<INT32_MIN||mesh->hi[k]+d>INT32_MAX) return false;
    }
    const unsigned char *p=payload(mesh->buffer);
    int stride=tex?5:3;
    for(int i=0;i<mesh->width;i++,p+=mesh->height){
        if(i&&watch_native()) return false;
        int a[16];
        for(int j=0;j<=3*stride;j++) a[j]=word(p+4*j);
        for(int v=0;v<3;v++) for(int k=0;k<3;k++) a[v*stride+k]+=(int)args[k+2].i;
        if(tex){
            WinImage img={tex->width,tex->height,payload(tex->buffer),length(tex->buffer)};
            if(!win_uv(a,3,img)) return false;
        }else if(!win_draw3d(a,10)) return false;
    }
    return true;
}
#endif

int resource_call(ApiId id,const Value *p){
    switch(id){
    case API_console_resources_Texture:{
        int w=(int)p[0].i,h=(int)p[1].i;
        if(w<=0||h<=0||!raster_image_valid((RasterImage){w,h,payload(p[2]),length(p[2])})) return 0;
        return acquire((Resource){.kind=TEXTURE,.width=w,.height=h,.buffer=p[2]});
    }
    case API_console_resources_Mesh:{
        int count=(int)p[0].i;
        size_t n=length(p[1]);
        if(count<1||count>MAX_FACES) return 0;
        int stride=n==(size_t)count*40?40:n==(size_t)count*64?64:0;
        if(!stride) return 0;
        return acquire((Resource){.kind=stride==40?MESH:UV_MESH,.width=count,.height=stride,.buffer=p[1]});
    }
    case API_console_resources_Release:{
        Resource *r=resource_lookup((int)p[0].i);
        if(!r) return false;
        if(!--r->refs) discard(r);
        return true;
    }
    case API_console_resources_UsedBytes:return used;
    case API_console_resources_LimitBytes:return capacity();
#ifdef RESOURCE_GRAPHICS
    case API_console_resources_Sprite:{
        Resource *r=resource_lookup((int)p[0].i);
        return r&&r->kind==TEXTURE&&win_sprite(p[1].i,p[2].i,p[3].i,p[4].i,
                   r->width,r->height,payload(r->buffer),length(r->buffer));
    }
    case API_console_resources_DrawMesh:return draw_mesh(resource_lookup((int)p[0].i),p);
#endif
    default:return 0;
    }
}
