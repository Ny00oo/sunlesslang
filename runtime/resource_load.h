// Owner-only scheduler. Workers only mutate the staging area and cursors
// between background_start and publication of a terminal work state.
#include "sprite_bands.h"
enum { REQUESTS=32, FACE_SLICE=256 };
typedef struct {
    Background work;
    char sprite[65];
    SpriteWave wave;
    SlsAtlas atlas;
    Resource staging;
    SyncAtomic progress;
    Resource shape;
    const unsigned char *source;
    size_t bytes,offset;
    Resource *slot;
    int model_index,face;
    bool started,failed,full;
    uint64_t deadline;
} Load;
static Load loads[REQUESTS];
static struct { int id,priority; Resource *slot; } requests[REQUESTS];

static Resource *evict(void){
    Resource *old=NULL;
    for(int i=0;i<SLOTS;i++){
        Resource *r=&slots[i];
        if(r->idle&&(!old||r->idle<old->idle)) old=r;
    }
    if(old){
        pf_add(PF_EVICT,1);
        stream.cached-=(int)old->bytes;
        discard(old);
    }
    return old;
}

static int trim_cache(void){
    int bytes=stream.cached;
    while(stream.cached) evict();
    return bytes;
}

static bool make_room(int bytes){
    if(bytes>capacity()-(used-stream.cached)) return false;
    while(bytes>capacity()-used) evict();
    return true;
}

static bool set_budget(int memory,int slices,int millis){
    if(memory==0&&slices==0&&millis==0){
        for(int i=0;i<REQUESTS;i++) if(loads[i].slot) return false;
        trim_cache();
    }else if(memory<1||memory>host_capacity()||memory<used-stream.cached||
             slices<1||slices>REQUESTS||millis<1||millis>1000) return false;
    if(memory) for(int i=0;i<REQUESTS;i++)
        if(loads[i].slot&&loads[i].bytes>(size_t)memory) return false;
    stream.memory=memory;
    stream.slices=slices;
    stream.millis=millis;
    return make_room(0);
}

static int faces(const Load *l){
    return l->shape.kind==MESH||l->shape.kind==UV_MESH?l->shape.width:0;
}

static bool prepare_slice(Background *work){
    Load *l=(Load *)work;
    if(!l->full){
        uint64_t now;
        if(!watch_now_ms(&now)) return false;
        if(now>=l->deadline) return true; // defer an expired slice
    }
    while(l->offset<l->bytes){
        if(sync_load(&work->cancel)) return false;
        size_t n=l->bytes-l->offset;
        if(n>WATCH_CHUNK) n=WATCH_CHUNK;
        memcpy(l->shape.owned+l->offset,l->source+l->offset,n);
        l->offset+=n;
        if(!l->full) return true;
    }
    while(l->face<faces(l)){
        int end=l->face+FACE_SLICE;
        if(end>faces(l)) end=faces(l);
        if(!bounds_range(&l->shape,&work->cancel,l->face,end)) return false;
        l->face=end;
        if(!l->full) break;
    }
    return true;
}

static bool prepare_load(Background *work){
    Load *l=(Load *)work;
    if(!prepare_slice(work)) return false;
    size_t total=l->bytes+(size_t)faces(l)*l->shape.height;
    size_t done=l->offset+(size_t)l->face*l->shape.height;
    sync_store(&l->progress,(unsigned)(done*99/total));
    return true;
}

static Load *pending(Resource *r){
    for(int i=0;i<REQUESTS;i++) if(loads[i].slot==r) return &loads[i];
    return NULL;
}

static bool running(Load *l){
    if(l->sprite[0]) return wave_running(&l->wave);
    return l->started&&sync_load(&l->work.state)==BG_PENDING;
}

static int state(Resource *r){
    if(r->handle) return 1;
    Load *l=pending(r);
    if(l->failed) return -2;
    if(!l->started||running(l)) return 0;
    if(l->sprite[0]){
        if(!wave_ok(&l->wave)) return -2;
        return l->wave.end==(unsigned)r->height;
    }
    if(sync_load(&l->work.state)==BG_FAILED) return -2;
    return l->offset==l->bytes&&l->face==faces(l);
}

static int progress(Resource *r){
    int status=state(r);
    if(status) return status==1?100:status;
    Load *l=pending(r);
    if(l->sprite[0]){
        unsigned rows=0;
        for(unsigned i=0;i<l->wave.count;i++){
            SpriteBand *b=&l->wave.bands[i];
            if(!i) rows=b->first;
            if(sync_load(&b->work.state)==BG_READY) rows+=b->end-b->first;
        }
        return (int)(rows*99/r->height);
    }
    return (int)sync_load(&l->progress);
}

// Lazy entries pin their input but only reserve output on first dispatch.
static bool dispatch_load(Load *l,bool full,uint64_t deadline){
    if(!l->shape.model&&!l->shape.owned){
        if(!make_room((int)l->bytes)) return false;
        while(!vm_reserve(l->bytes)) if(!evict()) return false;
        l->shape.owned=malloc(l->bytes);
        if(!l->shape.owned){vm_unreserve(l->bytes);return false;}
        used+=(int)l->bytes;
        pf_memory(used,stream.cached);
    }
    if(l->sprite[0]){
        unsigned first=l->wave.end,end=(unsigned)l->shape.height;
        if(!full && end-first>SPRITE_ROWS) end=first+SPRITE_ROWS;
        SlsImage im={.width=l->shape.width,.height=l->shape.height,
                     .bytes=l->bytes,.rgba=l->shape.owned};
        if(!wave_start(&l->wave,im,(const char *)l->source,length(l->slot->buffer)-1,first,end)){
            l->failed=true;
            return false;
        }
        l->started=true;
        return true;
    }
    l->full=full;
    l->deadline=deadline;
    if(!background_start(&l->work)){l->failed=true;return false;}
    l->started=true;
    return true;
}

static bool preload(int id,int priority){
    if(!stream.memory||priority<0||priority>255) return false;
    for(int i=0;i<REQUESTS;i++) if(requests[i].slot&&requests[i].id==id){
        requests[i].priority=priority;
        return true;
    }
    return false;
}

static int stream_step(void){
    uint64_t now;
    if(!stream.memory||!watch_now_ms(&now)) return 0;
    uint64_t deadline=now+stream.millis;
    bool visited[REQUESTS]={false};
    int issued=0;
    while(issued<stream.slices){
        int best=-1;
        for(int i=0;i<REQUESTS;i++){
            Resource *r=requests[i].slot;
            if(!r||visited[i]||requests[i].priority<0||r->handle||running(pending(r))||state(r)) continue;
            if(best<0||requests[i].priority>requests[best].priority||
               (requests[i].priority==requests[best].priority&&requests[i].id<requests[best].id))
                best=i;
        }
        if(best<0||watch_poll()||!watch_now_ms(&now)||now>=deadline) break;
        Resource *r=requests[best].slot;
        for(int j=0;j<REQUESTS;j++) if(requests[j].slot==r) visited[j]=true;
        if(dispatch_load(pending(r),false,deadline)) issued++;
    }
    return issued;
}

static void unref(Resource *r){
    if(--r->refs || r->pinned) return;
    if(r->handle){
        if(stream.memory&&r->owned&&r->kind!=COMPOSITE&&r->kind!=SKILL){
            r->idle=++stream.clock;
            stream.cached+=(int)r->bytes;
            pf_memory(used,stream.cached);
        }else discard(r);
        return;
    }
    Load *l=pending(r);
    pf_add(PF_DROP,1);
    if(l->sprite[0]) wave_join(&l->wave,true);
    else if(l->started) background_finish(&l->work,true);
    if(l->shape.owned){
        free(l->shape.owned);
        vm_unreserve(l->bytes);
        used-=(int)l->bytes;
    }
    if(!r->model) drop(r->buffer);
    l->slot=NULL;
    *r=(Resource){0};
}

static void clear_loads(void){
    for(int i=0;i<REQUESTS;i++) if(requests[i].slot){
        unref(requests[i].slot);
        requests[i].slot=NULL;
    }
    trim_cache();
}

static int publish(Resource *r){
    if(r->handle) return r->handle;
    Load *l=pending(r);
    if(running(l)) background_finish(&l->work,false);
    if(state(r)==0){
        if(!dispatch_load(l,true,0)) return 0;
        background_finish(&l->work,false);
    }
    if(state(r)!=1||serial>=INT32_MAX||watch_poll()) return 0;
    if(!r->model) drop(r->buffer);
    int refs=r->refs;
    *r=l->shape;
    r->refs=refs;
    r->handle=(int)++serial;
    pf_add(PF_PUBLISH,1);
    pf_add(PF_BYTES,l->bytes);
    if(r->model) models[l->model_index].handle=r->handle;
    l->slot=NULL;
    active++;
    return r->handle;
}

static int take_sprite(Load *l);
static int load_call(ApiId op,int id){
    for(int i=0;i<REQUESTS;i++){
        Resource *r=requests[i].slot;
        if(!r||requests[i].id!=id) continue;
        if(op==API_console_resources_LoadProgress) return progress(r);
        if(op==API_console_resources_LoadStatus) return state(r);
        if(op==API_console_resources_Activate&&state(r)==0) return 0;
        requests[i].slot=NULL;
        if(op==API_console_resources_CancelLoad){unref(r);return 1;}
        Load *l=r->handle?NULL:pending(r);
        if(l && l->sprite[0]) return take_sprite(l);
        int handle=publish(r);
        if(!handle) unref(r);
        else r->claimed++;
        return handle;
    }
    return (op==API_console_resources_LoadStatus||op==API_console_resources_LoadProgress)?-1:0;
}

static bool start_load(Resource *slot,Resource item,int model,size_t n){
    Load *l=NULL;
    for(int i=0;i<REQUESTS;i++) if(!loads[i].slot){l=&loads[i];break;}
    if(!l) return false;
    l->sprite[0]=0;
    l->shape=item;
    l->shape.buffer=(Value){0};
    l->model_index=model;
    l->bytes=n;
    l->shape.bytes=n;
    l->work.kind=PF_LOAD;
    l->work.prepare=prepare_load;
    l->offset=0;
    l->face=0;
    l->started=l->failed=false;
    atomic_init(&l->progress,0);
    if(!item.model){
        l->source=payload(item.buffer);
        item.buffer=hold(item.buffer);
    }
    *slot=item;
    l->slot=slot;
    if(!stream.memory&&!dispatch_load(l,true,0)){
        slot->refs=1;
        unref(slot);
        return false;
    }
    return true;
}

// Dimensions and format determine byte length. Compare equal content even
// across different VM objects, including requests that have not completed.
static int acquire(Resource item,bool async,int model){
    size_t n=item.model?0:item.owned?item.bytes:length(item.buffer);
    int max=capacity(),q=0;
    if(!item.model&&(!n||n>MAX_ITEM||n>(size_t)max)) return 0;
    if(async){
        while(q<REQUESTS&&requests[q].slot) q++;
        if(q==REQUESTS||serial>=INT32_MAX-1) return 0;
    }
    Resource *empty=NULL,*match=NULL;
    for(unsigned i=0;i<SLOTS;i++){
        Resource *r=&slots[i];
        if(!r->refs&&!r->idle&&!r->pinned){if(!empty) empty=r;continue;}
        if(r->model!=item.model||r->kind!=item.kind||r->width!=item.width||
           r->height!=item.height||r->vertices!=item.vertices) continue;
        if(!item.model&&(item.owned||r->buffer.obj!=item.buffer.obj)){
            size_t pos=0;
            while(pos<n){
                if(watch_poll()) return 0;
                size_t chunk=n-pos>WATCH_CHUNK?WATCH_CHUNK:n-pos;
                if(memcmp(mesh_bytes(r)+pos,mesh_bytes(&item)+pos,chunk)) break;
                pos+=chunk;
            }
            if(pos!=n) continue;
        }
        match=r;
        break;
    }
    pf_add(match?PF_HIT:PF_MISS,1);
    if(match){
        if(match->refs==INT_MAX) return 0;
        if(match->pinned&&!match->refs){
            if(serial>=INT32_MAX-(async?1u:0u)) return 0;
            match->handle=(int)++serial;
        }
        if(match->idle){
            if(serial>=INT32_MAX) return 0;
            pf_add(PF_REUSE,1);
            match->idle=0;
            stream.cached-=(int)match->bytes;
            match->handle=(int)++serial;
        }
        if(!async&&!publish(match)) return 0;
    }else{
        if(serial>=INT32_MAX) return 0;
        if(!async&&!make_room((int)n)) return 0;
        if(!empty) empty=evict();
        if(!empty) return 0;
        match=empty;
        if(async){
            if(!start_load(match,item,model,n)) return 0;
        }else{
            if(item.kind!=TEXTURE&&!bounds_range(&item,NULL,0,item.width)) return 0;
            if(!item.owned&&!item.model) item.buffer=hold(item.buffer);
            item.handle=(int)++serial;
            if(item.model) models[model].handle=item.handle;
            *match=item;
            used+=(int)n;
            pf_memory(used,stream.cached);
            active++;
        }
    }
    match->refs++;
    if(!async){match->claimed++;return match->handle;}
    pf_add(PF_REQUEST,1);
    requests[q].priority=-1;
    requests[q].slot=match;
    return requests[q].id=(int)++serial;
}
