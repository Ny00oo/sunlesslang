// Included by resources.c. The owner alone modifies slots, pins and tickets.
// The worker receives immutable input and writes only its private staging area.
enum { REQUESTS=32 };
typedef struct {
    Background work;
    Resource shape; // raw pointers only, never a guest Value
    const unsigned char *source;
    size_t bytes;
    Resource *slot;
    int model_index;
} Load;
static Load loads[REQUESTS];
static struct { int id; Resource *slot; } requests[REQUESTS];

static bool prepare_load(Background *work){
    Load *l=(Load *)work;
    for(size_t offset=0;offset<l->bytes;){
        if(sync_load(&work->cancel)) return false;
        size_t n=l->bytes-offset;
        if(n>WATCH_CHUNK) n=WATCH_CHUNK;
        memcpy(l->shape.owned+offset,l->source+offset,n);
        offset+=n;
    }
    return l->shape.kind==TEXTURE||l->shape.kind==BUFFER||
           bounds(&l->shape,&work->cancel);
}

static Load *pending(Resource *r){
    for(int i=0;i<REQUESTS;i++) if(loads[i].slot==r) return &loads[i];
    return NULL;
}

static void unref(Resource *r){
    if(--r->refs) return;
    if(r->handle){discard(r);return;}
    Load *l=pending(r);
    background_finish(&l->work,true);
    if(!r->model){
        free(l->shape.owned);
        vm_unreserve(l->bytes);
        used-=(int)l->bytes;
        drop(r->buffer);
    }
    l->slot=NULL;
    *r=(Resource){0};
}

static void clear_loads(void){
    for(int i=0;i<REQUESTS;i++) if(requests[i].slot){
        unref(requests[i].slot);
        requests[i].slot=NULL;
    }
}

static int state(Resource *r){
    if(r->handle) return 1;
    unsigned s=sync_load(&pending(r)->work.state);
    return s==BG_FAILED?-2:(int)s;
}

static int publish(Resource *r){
    if(r->handle) return r->handle;
    Load *l=pending(r);
    background_finish(&l->work,false);
    if(state(r)!=1||serial>=INT32_MAX||watch_poll()) return 0;
    if(!r->model) drop(r->buffer);
    int refs=r->refs;
    *r=l->shape;
    r->refs=refs;
    r->handle=(int)++serial;
    if(r->model) models[l->model_index].handle=r->handle;
    l->slot=NULL;
    active++;
    return r->handle;
}

static int load_call(ApiId op,int id){
    for(int i=0;i<REQUESTS;i++){
        Resource *r=requests[i].slot;
        if(!r||requests[i].id!=id) continue;
        if(op==API_console_resources_LoadStatus) return state(r);
        if(op==API_console_resources_Activate&&state(r)==0) return 0;
        requests[i].slot=NULL;
        if(op==API_console_resources_CancelLoad){unref(r);return 1;}
        int handle=publish(r);
        if(!handle) unref(r);
        else r->claimed++;
        return handle;
    }
    return op==API_console_resources_LoadStatus?-1:0;
}

static bool start_load(Resource *slot,Resource item,int model,size_t n){
    Load *l=NULL;
    for(int i=0;i<REQUESTS;i++) if(!loads[i].slot){l=&loads[i];break;}
    if(!l) return false;
    l->shape=item;
    l->shape.buffer=(Value){0};
    l->model_index=model;
    l->bytes=n;
    l->shape.bytes=n;
    l->work.prepare=prepare_load;
    if(!item.model){
        if(!vm_reserve(n)) return false;
        l->shape.owned=malloc(n);
        if(!l->shape.owned){vm_unreserve(n);return false;}
        l->source=payload(item.buffer);
    }
    if(!background_start(&l->work)){
        if(!item.model){free(l->shape.owned);vm_unreserve(n);}
        return false;
    }
    if(!item.model) item.buffer=hold(item.buffer);
    *slot=item;
    l->slot=slot;
    used+=(int)n;
    return true;
}

// Dimensions and format determine byte length. Compare equal content even
// across different VM objects, including requests that have not completed.
static int acquire(Resource item,bool async,int model){
    size_t n=item.model?0:length(item.buffer);
    int max=capacity(),q=0;
    if(!item.model&&(!n||n>MAX_ITEM||n>(size_t)max)) return 0;
    if(async){
        while(q<REQUESTS&&requests[q].slot) q++;
        if(q==REQUESTS||serial>=INT32_MAX-1) return 0;
    }
    Resource *empty=NULL,*match=NULL;
    for(unsigned i=0;i<SLOTS;i++){
        Resource *r=&slots[i];
        if(!r->refs){if(!empty) empty=r;continue;}
        if(r->model!=item.model||r->kind!=item.kind||r->width!=item.width||
           r->height!=item.height||r->vertices!=item.vertices) continue;
        if(!item.model&&r->buffer.obj!=item.buffer.obj){
            size_t pos=0;
            while(pos<n){
                if(watch_poll()) return 0;
                size_t chunk=n-pos>WATCH_CHUNK?WATCH_CHUNK:n-pos;
                if(memcmp(mesh_bytes(r)+pos,payload(item.buffer)+pos,chunk)) break;
                pos+=chunk;
            }
            if(pos!=n) continue;
        }
        match=r;
        break;
    }
    if(match){
        if(match->refs==INT_MAX) return 0;
        if(!async&&!publish(match)) return 0;
    }else{
        if(!empty||n>(size_t)(max-used)||serial>=INT32_MAX) return 0;
        match=empty;
        if(async){
            if(!start_load(match,item,model,n)) return 0;
        }else{
            if(item.kind!=TEXTURE&&!bounds(&item,NULL)) return 0;
            if(!item.model) item.buffer=hold(item.buffer);
            item.handle=(int)++serial;
            if(item.model) models[model].handle=item.handle;
            *match=item;
            used+=(int)n;
            active++;
        }
    }
    match->refs++;
    if(!async){match->claimed++;return match->handle;}
    requests[q].slot=match;
    return requests[q].id=(int)++serial;
}
