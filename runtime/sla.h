// Immutable VM-local SLA1 clips. Only preprocessing tasks touch disjoint tracks.
enum { SLA_EVENTS=256, SLA_LIMIT=65536 };
typedef struct { int ms,id,kind; } ClipEvent;
typedef struct {
    Rig rig;
    int duration,loop,events,bones,keys,bindings;
    ClipEvent event[SLA_EVENTS];
    char source[];
} Clip;

typedef struct {
    Clip *clip;
    int track[BONES],invalid[BONES+1];
} ClipBuild;

static void clip_sort(void *ctx,unsigned lane){
    ClipBuild *build=ctx;
    Clip *c=build->clip;
    if(lane==(unsigned)c->bones){
        // Stable ordering retains the source order for simultaneous events.
        for(int i=1;i<c->events;i++){
            ClipEvent e=c->event[i];
            int j=i;
            while(j && c->event[j-1].ms>e.ms){
                c->event[j]=c->event[j-1];
                j--;
            }
            c->event[j]=e;
        }
        return;
    }
    Bone *b=&c->rig.bones[build->track[lane]];
    for(int i=1;i<b->count;i++){
        BoneKey k=b->keys[i];
        int j=i;
        while(j && b->keys[j-1].ms>k.ms){
            b->keys[j]=b->keys[j-1];
            j--;
        }
        if(j && b->keys[j-1].ms==k.ms){ build->invalid[lane]=1; return; }
        b->keys[j]=k;
    }
}

static void clip_spaces(const char **p,const char *end){
    while(*p<end && (**p==' ' || **p=='\t')) (*p)++;
}

static bool clip_args(const char *p,const char *end,int *args,int count){
    for(int i=0;i<count;i++){
        if(p==end || (*p!=' ' && *p!='\t')) return false;
        clip_spaces(&p,end);
        bool negative=p<end && *p=='-';
        if(negative) p++;
        if(p==end || *p<'0' || *p>'9') return false;
        int n=0;
        while(p<end && *p>='0' && *p<='9'){
            int digit=*p++-'0';
            if(n>(INT_MAX-digit)/10) return false;
            n=n*10+digit;
        }
        args[i]=negative?-n:n;
    }
    clip_spaces(&p,end);
    return p==end;
}

static const char *clip_parse(Clip *c,const char *src,size_t len,bool parallel,size_t *offset){
    ClipBuild build={.clip=c};
    const char *p=src,*limit=src+len;
    if(len>=3 && !memcmp(src,"\xef\xbb\xbf",3)) p+=3;
    while(p<limit){
        const char *start=p;
        while(p<limit && *p!=';' && *p!='\n' && *p!='\r') p++;
        const char *end=p;
        if(p<limit) p++;
        clip_spaces(&start,end);
        if(start==end) continue;
        *offset=(size_t)(start-src);
        if(parallel && watch_poll()) return "interrupted";
        const char *args=start;
        while(args<end && *args!=' ' && *args!='\t') args++;
        size_t n=(size_t)(args-start);
        int a[5];
        if(!c->duration){
            if(n!=4 || memcmp(start,"SLA1",4) || !clip_args(args,end,a,2) ||
               a[0]<1 || (unsigned)a[1]>1) return "invalid SLA1 header";
            c->duration=a[0];
            c->loop=a[1];
            c->rig.period=c->loop?c->duration:0;
        }else if(n==4 && !memcmp(start,"bone",4)){
            if(!clip_args(args,end,a,5) || (unsigned)a[0]>=BONES || a[1]<-1 || a[1]>=a[0] ||
               (a[1]>=0 && !c->rig.bones[a[1]].defined) || !bone_range(a[2]) ||
               !bone_range(a[3])) return "invalid bone";
            Bone *b=&c->rig.bones[a[0]];
            if(b->defined) return "duplicate bone";
            b->defined=true;
            b->parent=a[1];
            b->rest=(BoneKey){0,a[2],a[3],a[4]%360};
            build.track[c->bones++]=a[0];
        }else if(n==3 && !memcmp(start,"key",3)){
            if(!clip_args(args,end,a,5) || (unsigned)a[0]>=BONES || a[1]<0 ||
               a[1]>c->duration || !bone_range(a[2]) || !bone_range(a[3])) return "invalid key";
            Bone *b=&c->rig.bones[a[0]];
            if(!b->defined || b->count>=BONE_KEYS) return "missing bone or key limit";
            b->keys[b->count++]=(BoneKey){a[1],a[2],a[3],a[4]%360};
            c->keys++;
        }else if(n==4 && !memcmp(start,"bind",4)){
            if(!clip_args(args,end,a,4) || (unsigned)a[0]>=PARTS || (unsigned)a[1]>=BONES ||
               !c->rig.bones[a[1]].defined || c->rig.links[a[0]].bone ||
               !bone_range(a[2]) || !bone_range(a[3])) return "invalid binding";
            c->rig.links[a[0]]=(Binding){a[1]+1,a[2],a[3]};
            c->bindings++;
        }else{
            int kind=0;
            if(n==5 && !memcmp(start,"event",5)) kind=1;
            else if(n==5 && !memcmp(start,"sound",5)) kind=2;
            else if(n==6 && !memcmp(start,"effect",6)) kind=3;
            else if(n==5 && !memcmp(start,"hiton",5)) kind=4;
            else if(n==6 && !memcmp(start,"hitoff",6)) kind=5;
            else return "unknown SLA1 command";
            if(!clip_args(args,end,a,2) || a[0]<0 || a[0]>c->duration ||
               (c->loop && a[0]==c->duration) || a[1]<0 || (kind>=4 && a[1]>=32) || c->events>=SLA_EVENTS)
                return "invalid event or event limit";
            c->event[c->events++]=(ClipEvent){a[0],a[1],kind};
        }
    }
    *offset=0;
    if(!c->bones) return "missing bone";
    if(parallel){
        if(watch_native_many((uint64_t)c->keys+c->bones+c->events)) return "work limit";
        vm_tiles_kind(clip_sort,&build,(unsigned)c->bones+1,PF_MOTION);
        if(watch_poll()) return "interrupted";
    }else for(int i=0;i<=c->bones;i++) clip_sort(&build,(unsigned)i);
    for(int i=0;i<c->bones;i++) if(build.invalid[i]) return "duplicate key time";
    return NULL;
}

const char *animation_probe(const char *src,size_t len,int info[6],size_t *offset){
    *offset=0;
    if(!src || len>SLA_LIMIT) return "SLA1 source limit";
    Clip *c=calloc(1,sizeof *c);
    if(!c) return "allocation failed";
    const char *error=clip_parse(c,src,len,false,offset);
    if(!error){
        info[0]=c->duration; info[1]=c->loop; info[2]=c->bones;
        info[3]=c->keys; info[4]=c->bindings; info[5]=c->events;
    }
    free(c);
    return error;
}

static int animation_index(const char *name){
    size_t n=strlen(name);
    if(n<5 || n>64 || strcmp(name+n-4,".sla") ||
       strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=n-4) return -2;
    for(int i=0;i<animation_count;i++) if(!strcmp(animations[i].name,name)) return i;
    return -1;
}

static bool define_animation(const char *name,const char *src,size_t len){
    if(len>SLA_LIMIT || animation_count==SLOTS || animation_index(name)!=-1) return false;
    size_t bytes=sizeof(Clip)+len;
    Resource *slot=NULL;
    for(int i=0;i<SLOTS;i++){
        Resource *r=&slots[i];
        if(r->kind==ANIMATION && r->bytes==bytes){
            if(watch_poll()) return false;
            if(!memcmp(((Clip *)r->owned)->source,src,len)){
                strcpy(animations[animation_count].name,name);
                animations[animation_count++].clip=r;
                pf_add(PF_HIT,1);
                return true;
            }
        }
    }
    if(!make_room((int)bytes) || serial>=INT32_MAX) return false;
    for(int i=0;i<SLOTS;i++){
        Resource *r=&slots[i];
        if(!r->refs && !r->idle && !r->pinned){ slot=r; break; }
    }
    if(!slot) slot=evict();
    if(!slot || !vm_reserve(bytes)) return false;
    Clip *c=calloc(1,bytes);
    size_t offset;
    if(!c || clip_parse(c,src,len,true,&offset)){
        free(c);
        vm_unreserve(bytes);
        return false;
    }
    memcpy(c->source,src,len);
    *slot=(Resource){.kind=ANIMATION,.pinned=true,.handle=(int)++serial,
                     .owned=(unsigned char *)c,.bytes=bytes};
    strcpy(animations[animation_count].name,name);
    animations[animation_count++].clip=slot;
    used+=(int)bytes;
    active++;
    pf_add(PF_MISS,1);
    pf_memory(used,stream.cached);
    return true;
}

// Count occurrences through t inclusively, without iterating skipped cycles.
static int64_t events_through(const Clip *c,int t){
    if(t<0) return 0;
    int64_t n=0;
    if(c->loop){
        n=(int64_t)(t/c->duration)*c->events;
        t%=c->duration;
    }
    int lo=0,hi=c->events;
    while(lo<hi){
        int mid=(lo+hi)/2;
        if(c->event[mid].ms<=t) lo=mid+1;
        else hi=mid;
    }
    return n+lo;
}

static int animation_call(ApiId id,const Value *p){
    bool apply=id==API_console_resources_ApplyAnimation;
    Resource *r=resource_lookup((int)p[apply?1:0].i);
    if(!r || r->kind!=ANIMATION) return apply?0:-1;
    const Clip *c=(const Clip *)r->owned;
    if(apply){
        Resource *actor=resource_lookup((int)p[0].i);
        if(!actor || actor->kind!=COMPOSITE || p[2].i<0) return 0;
        for(int i=0;i<PARTS;i++)
            if(c->rig.links[i].bone && !composition(actor)->parts[i].source) return 0;
        Rig *rig=ensure_rig(actor);
        if(!rig) return 0;
        if(rig->clip!=c){
            *rig=c->rig;
            rig->clip=c;
        }
        rig->controlled=false;
        rig->time=(int)p[2].i;
        evaluate_rig(rig);
        composition(actor)->dirty=1;
        return 1;
    }
    if(id==API_console_resources_AnimationInfo){
        int fields[]={c->duration,c->loop,c->bones,c->keys,c->bindings,c->events};
        return (unsigned)p[1].i<6?fields[p[1].i]:-1;
    }
    int start=(int)p[1].i,end=(int)p[2].i;
    if(start< -1 || end<0 || end<start) return -1;
    int64_t base=events_through(c,start),count=events_through(c,end)-base;
    if(id==API_console_resources_EventCount) return count>INT_MAX?INT_MAX:(int)count;
    if(p[3].i<0 || p[3].i>=count) return -1;
    int64_t index=base+p[3].i;
    ClipEvent e=c->event[index%c->events];
    if(p[4].i==2) return e.kind;
    if(p[4].i==0) return e.id;
    if(p[4].i==1) return (int)((index/c->events)*c->duration+e.ms);
    return -1;
}
