// VM thread only. Names pin cache slots, never guest-visible handles.
static int sprite_index(const char *name){
    size_t n=strlen(name);
    if(n<5 || n>64 || strcmp(name+n-4,".sls") ||
       strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=n-4)
        return -2;
    for(int i=0;i<sprite_count;i++)
        if(!strcmp(sprites[i].name,name)) return i;
    return -1;
}

static Load *sprite_pending(const char *name,int *count){
    *count=sprite_count;
    for(int i=0;i<REQUESTS;i++) if(loads[i].slot && loads[i].sprite[0]){
        if(!strcmp(loads[i].sprite,name)) return &loads[i];
        (*count)++;
    }
    return NULL;
}

static bool define_sprite(const char *name,const char *source,size_t len){
    int count;
    if(sprite_index(name)!=-1 || sprite_pending(name,&count) || count>=SLOTS) return false;
    SlsImage im;
    if(sls_probe(source,len,&im) || im.bytes>(size_t)capacity()) return false;
    // Charge both the zero-filled canvas and all raster work in 256-pixel units.
    if(watch_native_many((im.work+im.bytes/4+255)/256)) return false;
    size_t bytes=im.bytes;
    while(!vm_reserve(bytes)) if(!evict()) return false;
    bool ok;
    if(cpu_current()->threads>2 && im.height>=SPRITE_ROWS){
        SpriteWave wave={0};
        im.rgba=malloc(bytes);
        ok=im.rgba && wave_start(&wave,im,source,len,0,im.height);
        if(ok){
            wave_join(&wave,false);
            ok=wave_ok(&wave);
        }
    }else ok=!sls_decode_checked(source,len,&im,watch_poll);
    if(!ok || watch_poll()){
        free(im.rgba);
        vm_unreserve(bytes);
        return false;
    }

    // acquire adopts the decoded allocation only on a cache miss. An identical
    // raw or pending texture keeps its existing storage and references.
    Resource item={.kind=TEXTURE,.width=(int)im.width,.height=(int)im.height,
                   .bytes=im.bytes,.owned=im.rgba};
    int handle=acquire(item,false,-1);
    Resource *r=resource_lookup(handle);
    if(!r || r->owned!=im.rgba){
        free(im.rgba);
        vm_unreserve(bytes);
    }
    if(!r) return false;
    r->pinned=true;
    sprites[sprite_count].atlas=im.atlas;
    strcpy(sprites[sprite_count].name,name);
    sprites[sprite_count++].texture=r;
    r->claimed--;
    unref(r);
    return true;
}

static int open_pinned(Resource *r){
    if(r->refs==INT_MAX) return 0;
    if(!r->refs){
        if(serial>=INT32_MAX) return 0;
        r->handle=(int)++serial;
    }
    r->refs++;
    r->claimed++;
    pf_add(PF_HIT,1);
    return r->handle;
}

static int open_sprite(const char *name){
    int i=sprite_index(name);
    return i<0?0:open_pinned(sprites[i].texture);
}

// Pending sprites live outside the texture slots until their RGBA is complete.
// A second open shares work, but owns an independently cancellable ticket.
static int queue_sprite(const char *name,const Value *source){
    int q=0,count;
    while(q<REQUESTS && requests[q].slot) q++;
    if(q==REQUESTS || serial>=INT32_MAX-1) return 0;
    int index=sprite_index(name);
    if(index==-2) return 0;
    Load *l=sprite_pending(name,&count);
    Resource *r;
    if(source){
        if(index!=-1 || l || count>=SLOTS) return 0;
        SlsImage im;
        if(sls_probe((const char *)payload(*source),length(*source)-1,&im) ||
           im.bytes>(size_t)capacity() || watch_native_many((im.work+im.bytes/4+255)/256)) return 0;
        for(int i=0;i<REQUESTS;i++) if(!loads[i].slot){ l=&loads[i]; break; }
        if(!l) return 0;
        strcpy(l->sprite,name);
        l->wave.count=l->wave.end=0;
        l->started=l->failed=false;
        l->atlas=im.atlas;
        l->bytes=im.bytes;
        l->source=payload(*source);
        l->shape=(Resource){.kind=TEXTURE,.width=im.width,.height=im.height,.bytes=im.bytes};
        r=l->slot=&l->staging;
        *r=l->shape;
        r->buffer=hold(*source);
        r->refs=1;
        if(!stream.memory && !dispatch_load(l,true,0)){ unref(r); return 0; }
    }else if(l){
        r=l->slot;
        r->refs++;
    }else{
        if(index<0) return 0;
        r=resource_lookup(open_sprite(name));
        if(!r) return 0;
        r->claimed--;
    }
    pf_add(PF_REQUEST,1);
    requests[q].priority=-1;
    requests[q].slot=r;
    return requests[q].id=(int)++serial;
}

// The first consumer commits the image. Move remaining tickets to the shared
// cache entry before freeing the staging slot, preserving each reference.
static int take_sprite(Load *l){
    Resource *staged=l->slot;
    if(running(l)) wave_join(&l->wave,false);
    if(state(staged)==0 && dispatch_load(l,true,0)) wave_join(&l->wave,false);
    if(state(staged)!=1 || watch_poll()){ unref(staged); return 0; }
    used-=(int)l->bytes;
    int handle=acquire(l->shape,false,-1);
    Resource *r=resource_lookup(handle);
    if(!r || r->refs>INT_MAX-(staged->refs-1)){
        if(r){ r->claimed--; unref(r); }
        used+=(int)l->bytes;
        unref(staged);
        return 0;
    }
    if(r->owned!=l->shape.owned){
        free(l->shape.owned);
        vm_unreserve(l->bytes);
    }
    r->pinned=true;
    sprites[sprite_count].atlas=l->atlas;
    strcpy(sprites[sprite_count].name,l->sprite);
    sprites[sprite_count++].texture=r;
    r->refs+=staged->refs-1;
    for(int i=0;i<REQUESTS;i++) if(requests[i].slot==staged) requests[i].slot=r;
    drop(staged->buffer);
    l->slot=NULL;
    pf_add(PF_PUBLISH,1);
    pf_add(PF_BYTES,l->bytes);
    return handle;
}

// Timing belongs to the virtual name. Equal pixel buffers can have distinct clips.
static int sprite_frame(ApiId id,const Value *p){
    int arg=id==API_console_resources_FrameCount?0:id==API_console_resources_FrameAt?1:
            id==API_console_resources_FrameInfo?2:6;
    int i=sprite_index((const char *)payload(p[arg]));
    const SlsAtlas *a=i<0?NULL:&sprites[i].atlas;
    if(id==API_console_resources_FrameCount) return a?(int)a->count:0;
    bool draw=id==API_console_resources_DrawFrame;
    if(!a || !a->count) return draw?0:-1;
    if(id==API_console_resources_FrameAt){
        if(p[0].i<0) return -1;
        unsigned t=(unsigned)p[0].i;
        if(a->loop) t%=a->duration;
        for(unsigned j=0;j<a->count;j++){
            if(t<a->frames[j].ms) return (int)j;
            t-=a->frames[j].ms;
        }
        return (int)a->count-1;
    }
    unsigned index=(unsigned)p[draw?1:0].i;
    if(index>=a->count) return draw?0:-1;
    SlsFrame frame=a->frames[index];
    int u=(int)(index%a->columns*a->w),v=(int)(index/a->columns*a->h);
    if(!draw){
        switch(p[1].i){
        case 0:return frame.ms;
        case 1:return frame.x;
        case 2:return frame.y;
        case 3:return u;
        case 4:return v;
        case 5:return (int)a->w;
        case 6:return (int)a->h;
        case 7:return (int)a->duration;
        case 8:return (int)a->loop;
        default:return -1;
        }
    }
#ifdef RESOURCE_GRAPHICS
    Resource *r=resource_lookup((int)p[0].i);
    int w=(int)p[4].i,h=(int)p[5].i;
    if(r!=sprites[i].texture || w<=0 || h<=0) return 0;
    int64_t x=p[2].i-(int64_t)frame.x*w/a->w;
    int64_t y=p[3].i-(int64_t)frame.y*h/a->h;
    if(x<INT_MIN || x>INT_MAX || y<INT_MIN || y>INT_MAX) return 0;
    WinImage img={r->width,r->height,mesh_bytes(r),(size_t)r->width*r->height*4};
    return win_region((int)x,(int)y,w,h,u,v,(int)a->w,(int)a->h,img);
#else
    return 0;
#endif
}
