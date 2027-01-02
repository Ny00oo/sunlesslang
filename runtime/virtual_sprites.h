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

static bool define_sprite(const char *name,const char *source,size_t len){
    if(sprite_count==SLOTS || sprite_index(name)!=-1) return false;
    SlsImage im;
    if(sls_probe(source,len,&im) || im.bytes>(size_t)capacity()) return false;
    // Charge both the zero-filled canvas and all raster work in 256-pixel units.
    if(watch_native_many((im.work+im.bytes/4+255)/256)) return false;
    size_t bytes=im.bytes;
    while(!vm_reserve(bytes)) if(!evict()) return false;
    if(sls_decode_checked(source,len,&im,watch_poll) || watch_poll()){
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
    strcpy(sprites[sprite_count].name,name);
    sprites[sprite_count++].texture=r;
    r->claimed--;
    unref(r);
    return true;
}

static int open_sprite(const char *name){
    int i=sprite_index(name);
    if(i<0) return 0;
    Resource *r=sprites[i].texture;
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
