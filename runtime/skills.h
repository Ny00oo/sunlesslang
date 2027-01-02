// VM-owned effect instances borrow immutable SLS atlases. Bone links are weak.
enum { FX_POINTS=24, FX_TICK=16 };
typedef struct { int x,y,size,frame; } FxPoint;
typedef struct {
    int sprite,kind,life,size,age,count;
    int actor,bone,dx,dy,x,y;
    bool started;
    FxPoint points[FX_POINTS];
} SkillFx;

static Bone *skill_bone(int handle,int index){
    Resource *r=resource_lookup(handle);
    if(!r || r->kind!=COMPOSITE || !r->rig || (unsigned)index>=BONES) return NULL;
    Bone *b=&((Rig *)r->rig)->bones[index];
    return b->defined?b:NULL;
}

static int skill_frame(const SlsAtlas *a,unsigned t){
    if(a->loop) t%=a->duration;
    for(unsigned i=0;i<a->count;i++){
        if(t<a->frames[i].ms) return (int)i;
        t-=a->frames[i].ms;
    }
    return (int)a->count-1;
}

static void skill_particles(SkillFx *s,int x,int y){
    const SlsAtlas *a=&sprites[s->sprite].atlas;
    static const int counts[]={12,8,16,10,12,18,24};
    int n=counts[s->kind];
    double t=(double)s->age/s->life;
    s->count=n;
    for(int i=0;i<n;i++){
        double angle=6.283185307179586*i/n;
        double phase=fmod(t+i*0.61803398875,1.0);
        double u=cos(angle),v=sin(angle),dx=0,dy=0,k=1;
        switch(s->kind){
        case 0: // rising embers
            dx=u*(1-phase); dy=-phase*4; k=1-phase*.75; break;
        case 1: // ice shards
            dx=u*t*4; dy=v*t*4+t*t; k=1-t*.6; break;
        case 2: // a jagged bolt with a fixed base
            dx=i?sin(i*47+s->age/48*13)*.45:0;
            dy=-i*.36; k=.75; break;
        case 3: // orbiting energy
            dx=cos(angle+6.283185307179586*t)*2;
            dy=sin(angle+6.283185307179586*t)*1.5; k=.7+.25*u; break;
        case 4: // drifting dust
            dx=u*(1+3*t)+t; dy=-t*(1+.5*v); k=.45+t*.65; break;
        case 5: // explosive burst
            dx=u*(1-t*.5)*t*(5+i%4); dy=v*(1-t*.5)*t*(5+i%4);
            k=1.3-t; break;
        case 6: // expanding shockwave
            dx=u*t*5; dy=v*t*5; k=1-t*.5; break;
        }
        int size=(int)round(s->size*k);
        s->points[i]=(FxPoint){x+(int)round(dx*s->size),y+(int)round(dy*s->size),
            size?size:1,skill_frame(a,(unsigned)s->age+(s->kind==6?0:i*19))};
    }
}

// Resample the swept segment on a fixed clock, bounding work after a long pause.
static void skill_trail(SkillFx *s,int x,int y,int previous){
    int ticks=s->age/FX_TICK-previous/FX_TICK;
    if(!s->started) s->count=0;
    else if(ticks){
        int add=ticks<FX_POINTS?ticks:FX_POINTS;
        int keep=s->count<FX_POINTS-add?s->count:FX_POINTS-add;
        memmove(s->points,s->points+s->count-keep,(size_t)keep*sizeof(FxPoint));
        s->count=keep;
        for(int i=add-1;i>=0;i--){
            int stamp=(s->age/FX_TICK-i)*FX_TICK;
            double f=(double)(stamp-previous)/(s->age-previous);
            s->points[s->count++]=(FxPoint){(int)round(s->x+f*(x-s->x)),
                                              (int)round(s->y+f*(y-s->y)),0,0};
        }
    }
    if(!s->count) s->points[s->count++]=(FxPoint){x,y,0,0};
    for(int i=0;i<s->count;i++){
        s->points[i].size=1+(s->size-1)*(i+1)/s->count;
        s->points[i].frame=skill_frame(&sprites[s->sprite].atlas,(unsigned)s->age+(s->count-1-i)*FX_TICK);
    }
}

static int skill_call(ApiId id,const Value *p){
    if(id==API_console_resources_Skill){
        int kind=(int)p[0].i,life=(int)p[1].i,size=(int)p[2].i;
        int i=sprite_index((const char *)payload(p[3]));
        if((unsigned)kind>=8 || life<1 || size<1 || size>256 ||
           i<0 || !sprites[i].atlas.count) return 0;
        Resource *r=new_mutable(SKILL,0,0,sizeof(SkillFx));
        if(!r) return 0;
        *(SkillFx *)(void *)r->owned=(SkillFx){.kind=kind,.life=life,.size=size,.sprite=i,.bone=-1};
        return r->handle;
    }
    Resource *r=resource_lookup((int)p[0].i);
    if(!r || r->kind!=SKILL) return id==API_console_resources_SkillInfo?-1:0;
    SkillFx *s=(SkillFx *)(void *)r->owned;
    if(id==API_console_resources_AttachSkill){
        int actor=(int)p[1].i,bone=(int)p[2].i;
        if((actor?!skill_bone(actor,bone):bone!=-1) ||
           !bone_range(p[3].i) || !bone_range(p[4].i)) return 0;
        s->actor=actor; s->bone=bone; s->dx=(int)p[3].i; s->dy=(int)p[4].i;
        s->started=false; s->count=0;
        return 1;
    }
    if(id==API_console_resources_StepSkill){
        if(p[1].i<0) return 0;
        int64_t x=p[2].i,y=p[3].i;
        if(s->actor){
            Bone *b=skill_bone(s->actor,s->bone);
            if(!b) return 0;
            x+=(int64_t)round(b->x+b->c*s->dx-b->s*s->dy);
            y+=(int64_t)round(b->y+b->s*s->dx+b->c*s->dy);
        }else{ x+=s->dx; y+=s->dy; }
        if(x< -1000000000 || x>1000000000 || y< -1000000000 || y>1000000000) return 0;
        int previous=s->age;
        s->age=p[1].i>=s->life-previous?s->life:previous+(int)p[1].i;
        if(s->age==s->life) s->count=0;
        else if(s->kind==7) skill_trail(s,(int)x,(int)y,previous);
        else skill_particles(s,(int)x,(int)y);
        s->x=(int)x; s->y=(int)y; s->started=true;
        return 1;
    }
    if(id==API_console_resources_SkillInfo){
        int i=(int)p[1].i,field=(int)p[2].i;
        if(field==0) return s->count;
        if(field==1) return s->age;
        if((unsigned)i>=(unsigned)s->count) return -1;
        FxPoint point=s->points[i];
        int values[]={point.x,point.y,point.size,point.frame};
        return field>=2 && field<=5?values[field-2]:-1;
    }
#ifdef RESOURCE_GRAPHICS
    const SlsAtlas *a=&sprites[s->sprite].atlas;
    Resource *tex=sprites[s->sprite].texture;
    WinImage img={tex->width,tex->height,mesh_bytes(tex),(size_t)tex->width*tex->height*4};
    for(int i=0;i<s->count;i++){
        FxPoint q=s->points[i];
        SlsFrame f=a->frames[q.frame];
        int64_t x=(int64_t)q.x-p[1].i-(int64_t)f.x*q.size/a->w;
        int64_t y=(int64_t)q.y-p[2].i-(int64_t)f.y*q.size/a->h;
        if(x<INT_MIN || x>INT_MAX || y<INT_MIN || y>INT_MAX) continue;
        int u=(int)(q.frame%a->columns*a->w),v=(int)(q.frame/a->columns*a->h);
        if(watch_native_many(((unsigned)q.size*q.size+255)/256) ||
           !win_region((int)x,(int)y,q.size,q.size,u,v,(int)a->w,(int)a->h,img)) return 0;
    }
    return 1;
#else
    return 0;
#endif
}
