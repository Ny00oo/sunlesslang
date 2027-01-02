#include "resources.h"
#include "sls.h"
#include "background.h"
#include "watchdog.h"
#include "raster2d.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#if defined(SUNLESS_X11) || (defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY))
#include "winhost.h"
#define RESOURCE_GRAPHICS
#endif

enum { SLOTS=256, MAX_BYTES=16*1024*1024, MAX_ITEM=8*1024*1024, MAX_FACES=65536, MAX_BATCH=1024 };
typedef enum { TEXTURE, MESH, UV_MESH, BUFFER, COMPOSITE, ANIMATION, SKILL } ResourceKind;
typedef struct {
    int handle,refs,claimed;
    bool pinned; // virtual sprite names retain this texture until VM shutdown
    uint64_t idle;
    ResourceKind kind;
    int width,height; // mesh: triangle count and bytes per triangle
    int vertices; // zero for the original unindexed layout
    int32_t lo[3],hi[3];
    const unsigned char *model; // borrowed from the VM-local SLM store
    size_t bytes;
    unsigned char *owned;
    void *controller;
    void *rig; // optional, charged with its composite
    Value buffer; // one retained immutable Bytes, already charged to VM heap
} Resource;
static Resource slots[SLOTS];
static struct { char name[65]; Resource *texture; SlsAtlas atlas; } sprites[SLOTS];
static int sprite_count;
static struct { char name[65]; Resource *clip; } animations[SLOTS];
static int animation_count;
static int used,limit;
static uint32_t serial;
static unsigned active;

static struct {
    int memory,slices,millis,cached;
    uint64_t clock;
} stream;

static int host_capacity(void){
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

static int capacity(void){return stream.memory?stream.memory:host_capacity();}
static bool make_room(int bytes);
static const unsigned char *payload(Value v){
    return (const unsigned char *)(v.obj+1);
}
static size_t length(Value v){return v.obj->bytes-sizeof(Object);}

#include "slm.h"
static const unsigned char *mesh_bytes(const Resource *r){
    return r->model?r->model:r->owned?r->owned:payload(r->buffer);
}

static Resource *resource_lookup(int handle){
    if(handle>0) for(unsigned i=0;i<SLOTS;i++)
        if(slots[i].claimed&&slots[i].handle==handle) return &slots[i];
    return NULL;
}
static void discard(Resource *item){
    if(item->owned){
        vm_unreserve(item->bytes);
        used-=(int)item->bytes;
        free(item->controller);
        free(item->rig);
        free(item->owned);
    }else if(!item->model){
        used-=(int)length(item->buffer);
        drop(item->buffer);
    }
    *item=(Resource){0};
    active--;
}
static void clear_loads(void);
void resource_clear(void){
    clear_loads();
    if(active) for(unsigned i=0;i<SLOTS;i++) if(slots[i].handle) discard(&slots[i]);
    clear_models();
    memset(sprites,0,sizeof sprites);
    sprite_count=0;
    memset(animations,0,sizeof animations);
    animation_count=0;
    memset(&stream,0,sizeof stream);
    limit=0;
    // Never recycle a numeric handle, including after cancellation or a new VM.
}

static int32_t word(const unsigned char *p){
    uint32_t n=p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
    return n<=INT32_MAX?(int32_t)n:-1-(int32_t)(UINT32_MAX-n);
}

static const unsigned char *face_data(const Resource *mesh){
    return mesh_bytes(mesh)+(size_t)mesh->vertices*(mesh->kind==MESH?12:20);
}

// Validate all references before publication. Only referenced vertices
// contribute to bounds, so unused vertices cannot break translation.
static bool bounds_range(Resource *item,const SyncAtomic *cancel,int first,int end){
    const unsigned char *base=mesh_bytes(item),*p=face_data(item);
    int stride=item->kind==MESH?12:20;
    if(!first) for(int k=0;k<3;k++){
        item->lo[k]=INT32_MAX;
        item->hi[k]=INT32_MIN;
    }
    p+=(size_t)first*item->height;
    for(int i=first;i<end;i++,p+=item->height){
        if(!(i%256)&&(cancel?sync_load(cancel)!=0:watch_poll()!=NULL)) return false;
        for(int v=0;v<3;v++){
            const unsigned char *point;
            if(item->vertices){
                int32_t index=word(p+4*v);
                if(index<0||index>=item->vertices) return false;
                point=base+index*stride;
            }else point=p+v*stride;
            for(int k=0;k<3;k++){
                int32_t x=word(point+4*k);
                if(x<item->lo[k]) item->lo[k]=x;
                if(x>item->hi[k]) item->hi[k]=x;
            }
        }
    }
    return true;
}

#include "resource_load.h"
#include "virtual_sprites.h"
#include "composite.h"
#include "sla.h"
#include "controller.h"
#include "skills.h"

typedef struct {
    Resource *mesh,*tex;
    int offset[3];
    int lo[3],hi[3];
} Draw;

static bool prepare_draw(Draw *d,const Value *args){
    Resource *mesh=resource_lookup((int)args[0].i);
    if(!mesh||(mesh->kind!=MESH&&mesh->kind!=UV_MESH)) return false;
    Resource *tex=resource_lookup((int)args[1].i);
    if(mesh->kind==UV_MESH?!ready_texture(tex):args[1].i!=0) return false;
    d->mesh=mesh;
    d->tex=tex;
    for(int k=0;k<3;k++){
        int64_t delta=args[2+k].i;
        if(mesh->lo[k]+delta<INT32_MIN||mesh->hi[k]+delta>INT32_MAX) return false;
        d->offset[k]=(int)delta;
        d->lo[k]=(int)(mesh->lo[k]+delta);
        d->hi[k]=(int)(mesh->hi[k]+delta);
    }
    return true;
}

static bool submit(Raster3D *target,const Draw *d){
    if(watch_poll()) return false;
    if(!raster_visible(target,d->lo,d->hi)) return true;
    const Resource *mesh=d->mesh,*tex=d->tex;
    const unsigned char *base=mesh_bytes(mesh),*p=face_data(mesh);
    int stride=tex?5:3;
    RasterTexture image={0};
    if(tex) image=(RasterTexture){mesh_bytes(tex),tex->width,tex->height};
    int records[R3_BATCH*16],count=0;
    for(int i=0;i<mesh->width;i++,p+=mesh->height){
        int *a=records+16*count;
        for(int v=0;v<3;v++){
            const unsigned char *point=mesh->vertices?base+word(p+4*v)*stride*4:p+v*stride*4;
            for(int k=0;k<stride;k++)
                a[v*stride+k]=word(point+4*k)+(k<3?d->offset[k]:0);
        }
        a[3*stride]=word(p+mesh->height-4);
        if(++count==R3_BATCH||i+1==mesh->width){
            if(!raster_batch3(target,records,count,tex?&image:NULL)) return false;
            count=0;
        }
    }
    return true;
}

// The VM has charged the first triangle. Reserve the rest even for culled
// objects. No raster writes until every handle, offset and budget is valid.
bool resource_draw(Raster3D *target,const Value *commands,int count){
    if(!target||!target->pixels||!commands||count<1||count>MAX_BATCH) return false;
    static Draw draws[MAX_BATCH]; // one active guest, synchronous dispatch
    int total=0;
    for(int i=0;i<count;i++){
        if(!(i%32)&&watch_poll()) return false;
        if(!prepare_draw(&draws[i],commands+5*i)) return false;
        total+=draws[i].mesh->width;
        if(total>MAX_FACES) return false;
    }
    if(total>1&&watch_native_many((uint64_t)total-1)) return false;
    for(int i=0;i<count;i++) if(!submit(target,&draws[i])) return false;
    return true;
}

int resource_call(ApiId id,const Value *p){
    switch(id){
    case API_console_resources_StreamBudget:
        return set_budget((int)p[0].i,(int)p[1].i,(int)p[2].i);
    case API_console_resources_Preload:return preload((int)p[0].i,(int)p[1].i);
    case API_console_resources_StreamStep:return stream_step();
    case API_console_resources_CachedBytes:return stream.cached;
    case API_console_resources_TrimCache:return trim_cache();
    case API_console_resources_DefineAnimation:
        return define_animation((const char *)payload(p[0]),(const char *)payload(p[1]),length(p[1])-1);
    case API_console_resources_OpenAnimation:{
        int i=animation_index((const char *)payload(p[0]));
        return i<0?0:open_pinned(animations[i].clip);
    }
    case API_console_resources_PendingEvents:
    case API_console_resources_NextEvent:
    case API_console_resources_LastEvent:
    case API_console_resources_HitActive:return timeline_call(id,p);
    case API_console_resources_Skill:
    case API_console_resources_AttachSkill:
    case API_console_resources_StepSkill:
    case API_console_resources_DrawSkill:
    case API_console_resources_SkillInfo:return skill_call(id,p);
    case API_console_resources_SetState:
    case API_console_resources_PlayState:
    case API_console_resources_StepState:
    case API_console_resources_StateInfo:return controller_call(id,p);
    case API_console_resources_AnimationInfo:
    case API_console_resources_ApplyAnimation:
    case API_console_resources_EventCount:
    case API_console_resources_EventInfo:return animation_call(id,p);
    case API_console_resources_SetBone:
    case API_console_resources_BindPart:
    case API_console_resources_BoneKey:
    case API_console_resources_ClearBoneKeys:
    case API_console_resources_Pose:
    case API_console_resources_BonePoint:return rig_call(id,p);
    case API_console_resources_Composite:return new_composite((int)p[0].i,(int)p[1].i);
    case API_console_resources_SetPart:
    case API_console_resources_PartFrame:
    case API_console_resources_RemovePart:return change_part(id,p);
    case API_console_resources_CompositePixel:return composite_pixel(p);
    case API_console_resources_FrameCount:
    case API_console_resources_FrameAt:
    case API_console_resources_FrameInfo:
    case API_console_resources_DrawFrame:
        return sprite_frame(id,p);
    case API_console_resources_DefineSpriteAsync:
        return queue_sprite((const char *)payload(p[0]),p+1);
    case API_console_resources_OpenSpriteAsync:
        return queue_sprite((const char *)payload(p[0]),NULL);
    case API_console_resources_DefineSprite:
        return define_sprite((const char *)payload(p[0]),(const char *)payload(p[1]),length(p[1])-1);
    case API_console_resources_OpenSprite:
        return open_sprite((const char *)payload(p[0]));
    case API_console_resources_DefineModel:
        return define_model((const char *)payload(p[0]),(const char *)payload(p[1]));
    case API_console_resources_OpenModelAsync:
    case API_console_resources_OpenModel:{
        int i=model_index((const char *)payload(p[0]));
        if(i<0) return 0;
        return acquire((Resource){.kind=MESH,.model=models[i].data,.width=models[i].faces,.height=40},
                       id==API_console_resources_OpenModelAsync,i);
    }
    case API_console_resources_BufferAsync:
        if(length(p[0])>MAX_ITEM) return 0;
        return acquire((Resource){.kind=BUFFER,.width=(int)length(p[0]),.buffer=p[0]},true,-1);
    case API_console_resources_BufferByte:{
        Resource *r=resource_lookup((int)p[0].i);
        int index=(int)p[1].i;
        return r&&r->kind==BUFFER&&index>=0&&index<r->width?r->owned[index]:-1;
    }
    case API_console_resources_Activate:
    case API_console_resources_AwaitLoad:
    case API_console_resources_LoadProgress:
    case API_console_resources_LoadStatus:
    case API_console_resources_CancelLoad:
        return load_call(id,(int)p[0].i);
    case API_console_resources_TextureAsync:
    case API_console_resources_Texture:{
        int w=(int)p[0].i,h=(int)p[1].i;
        if(w<=0||h<=0||!raster_image_valid((RasterImage){w,h,payload(p[2]),length(p[2])})) return 0;
        return acquire((Resource){.kind=TEXTURE,.width=w,.height=h,.buffer=p[2]},id==API_console_resources_TextureAsync,-1);
    }
    case API_console_resources_MeshAsync:
    case API_console_resources_Mesh:{
        int count=(int)p[0].i;
        size_t n=length(p[1]);
        if(count<1||count>MAX_FACES) return 0;
        int stride=n==(size_t)count*40?40:n==(size_t)count*64?64:0;
        if(!stride) return 0;
        return acquire((Resource){.kind=stride==40?MESH:UV_MESH,.width=count,.height=stride,.buffer=p[1]},id==API_console_resources_MeshAsync,-1);
    }
    case API_console_resources_IndexedMeshAsync:
    case API_console_resources_IndexedMesh:{
        int vertices=(int)p[0].i,faces=(int)p[1].i;
        if(vertices<3||vertices>65536||faces<1||faces>MAX_FACES) return 0;
        size_t n=length(p[2]),records=(size_t)faces*16;
        ResourceKind kind;
        if(n==records+(size_t)vertices*12) kind=MESH;
        else if(n==records+(size_t)vertices*20) kind=UV_MESH;
        else return 0;
        return acquire((Resource){.kind=kind,.width=faces,.height=16,
                                  .vertices=vertices,.buffer=p[2]},id==API_console_resources_IndexedMeshAsync,-1);
    }
    case API_console_resources_Release:{
        Resource *r=resource_lookup((int)p[0].i);
        if(!r) return false;
        r->claimed--;
        unref(r);
        return true;
    }
    case API_console_resources_UsedBytes:return used;
    case API_console_resources_LimitBytes:return capacity();
#ifdef RESOURCE_GRAPHICS
    case API_console_resources_Sprite:{
        Resource *r=resource_lookup((int)p[0].i);
        return ready_texture(r)&&win_sprite(p[1].i,p[2].i,p[3].i,p[4].i,
                   r->width,r->height,mesh_bytes(r),(size_t)r->width*r->height*4);
    }
    case API_console_resources_DrawMesh:return resource_draw(win_mesh_target(),p,1);
    case API_console_resources_DrawBatch:{
        int count=(int)p[0].i;
        if(count<1||count>MAX_BATCH||p[1].obj->count!=5*count) return false;
        return resource_draw(win_mesh_target(),p[1].obj->values,count);
    }
#endif
    default:return 0;
    }
}
