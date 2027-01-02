// The immutable clip cache outlives every actor, even after Release.
enum { STATE_COUNT=8 };
typedef struct {
    const Clip *clip;
    int priority,interruptible;
} MotionState;

typedef struct {
    MotionState states[STATE_COUNT];
    LocalPose source[BONES],current[BONES];
    int state,blend;
    int64_t consumed;
} Controller;

// A cursor over immutable events avoids allocating a queue for skipped cycles.
static int timeline_call(ApiId id,const Value *p){
    Resource *actor=resource_lookup((int)p[0].i);
    if(!actor || actor->kind!=COMPOSITE || !actor->controller) return -1;
    Controller *ctl=actor->controller;
    Rig *rig=actor->rig;
    if(!rig || !rig->controlled) return -1;
    const Clip *c=ctl->states[ctl->state].clip;
    int64_t total=events_through(c,rig->time);
    if(id==API_console_resources_HitActive){
        if((unsigned)p[1].i>=32) return -1;
        // Only the most recent edge matters, at most one period back.
        for(int i=0;i<c->events && i<total;i++){
            ClipEvent e=c->event[(total-1-i)%c->events];
            if(e.kind>=4 && e.id==p[1].i) return e.kind==4;
        }
        return 0;
    }
    int64_t pending=total-ctl->consumed;
    if(id==API_console_resources_PendingEvents)
        return pending>INT_MAX?INT_MAX:(int)pending;
    if(id==API_console_resources_NextEvent){
        if(!pending) return 0;
        return c->event[ctl->consumed++ % c->events].kind;
    }
    if(!ctl->consumed) return -1;
    int64_t index=ctl->consumed-1;
    ClipEvent e=c->event[index%c->events];
    int time=(int)((index/c->events)*c->duration+e.ms);
    int fields[]={e.id,time,e.kind,rig->time-time};
    return (unsigned)p[1].i<4?fields[p[1].i]:-1;
}

static bool compatible_pose(const Rig *a,const Rig *b){
    for(int i=0;i<BONES;i++){
        if(a->bones[i].defined!=b->bones[i].defined ||
           a->bones[i].parent!=b->bones[i].parent) return false;
    }
    for(int i=0;i<PARTS;i++){
        Binding x=a->links[i],y=b->links[i];
        if(x.bone!=y.bone || x.px!=y.px || x.py!=y.py) return false;
    }
    return true;
}

static int controller_call(ApiId id,const Value *p){
    Resource *actor=resource_lookup((int)p[0].i);
    int fail=id==API_console_resources_StateInfo?-1:0;
    if(!actor || actor->kind!=COMPOSITE) return fail;
    Controller *ctl=actor->controller;
    Rig *rig=actor->rig;
    int n=(int)p[1].i;
    bool active=ctl && rig && rig->controlled;
    MotionState *old=active?&ctl->states[ctl->state]:NULL;
    bool done=active && !old->clip->loop && rig->time>=old->clip->duration && rig->time>=ctl->blend;
    if(id==API_console_resources_SetState){
        Resource *r=resource_lookup((int)p[2].i);
        if((unsigned)n>=STATE_COUNT || !r || r->kind!=ANIMATION ||
           p[3].i<0 || (unsigned)p[4].i>1 || (active && n==ctl->state)) return 0;
        if(!ctl){
            if(!make_room(sizeof *ctl) || !vm_reserve(sizeof *ctl)) return 0;
            ctl=calloc(1,sizeof *ctl);
            if(!ctl){ vm_unreserve(sizeof *ctl); return 0; }
            actor->controller=ctl;
            actor->bytes+=sizeof *ctl;
            used+=(int)sizeof *ctl;
            pf_memory(used,stream.cached);
        }
        ctl->states[n]=(MotionState){(const Clip *)r->owned,(int)p[3].i,(int)p[4].i};
        return 1;
    }
    if(id==API_console_resources_StateInfo){
        if(!active) return -1;
        int fields[]={ctl->state,rig->time,old->priority,old->interruptible,done,
                      ctl->blend>rig->time?ctl->blend-rig->time:0};
        return (unsigned)n<6?fields[n]:-1;
    }
    if(id==API_console_resources_PlayState){
        int blend=(int)p[2].i;
        if(!ctl || (unsigned)n>=STATE_COUNT || blend<0) return 0;
        MotionState next=ctl->states[n];
        if(!next.clip) return 0;
        if(active && !done){
            if(n==ctl->state) return 1; // repeated input never restarts a running clip
            if(next.priority<old->priority ||
               (next.priority==old->priority && !old->interruptible)) return 0;
        }
        const Rig *target=&next.clip->rig;
        for(int i=0;i<PARTS;i++)
            if(target->links[i].bone && !composition(actor)->parts[i].source) return 0;
        if(!active) blend=0;
        if(blend && !compatible_pose(rig,target)) return 0;
        rig=ensure_rig(actor);
        if(!rig) return 0;
        if(blend) memcpy(ctl->source,ctl->current,sizeof ctl->source);
        ctl->consumed=0;
        ctl->state=n;
        ctl->blend=blend;
        *rig=*target;
        rig->controlled=true;
        rig->clip=next.clip;
    }else{
        if(!active || n<0) return 0;
        int64_t t=(int64_t)rig->time+n;
        if(!old->clip->loop){
            int end=old->clip->duration>ctl->blend?old->clip->duration:ctl->blend;
            if(t>end) t=end;
        }
        if(t>INT_MAX) return 0;
        rig->time=(int)t;
    }
    double weight=rig->time<ctl->blend?(double)rig->time/ctl->blend:1;
    evaluate_pose(rig,ctl->source,weight,ctl->current);
    composition(actor)->dirty=1;
    return 1;
}
