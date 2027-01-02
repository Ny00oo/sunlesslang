// Actor-local rig. Parent indices always precede their children.
#include <math.h>
enum { BONES=32, BONE_KEYS=32, BONE_EXTENT=32767 };
typedef struct { int ms,x,y,angle; } BoneKey;
typedef struct {
    bool defined;
    int parent,count;
    BoneKey rest,keys[BONE_KEYS];
    double x,y,angle,c,s;
} Bone;
typedef struct { int bone,px,py; } Binding; // one-based bone, zero means unbound
typedef struct {
    Bone bones[BONES];
    Binding links[PARTS];
    int time,period;
    bool controlled;
    const void *clip; // borrowed from the VM-lifetime animation cache
} Rig;

static bool bone_range(int64_t v){ return v>=-BONE_EXTENT && v<=BONE_EXTENT; }

static double normalized_angle(double angle){
    angle=fmod(angle,360.0);
    return angle<0?angle+360.0:angle;
}

typedef struct { double x,y,angle; } LocalPose;

static void evaluate_pose(Rig *rig,const LocalPose *pose,double weight,LocalPose *output){
    int t=rig->period?rig->time%rig->period:rig->time;
    for(int i=0;i<BONES;i++){
        Bone *b=&rig->bones[i];
        if(!b->defined) continue;
        const BoneKey *a=&b->rest,*z=a;
        double f=0;
        if(b->count){
            int k=0;
            while(k<b->count && b->keys[k].ms<=t) k++;
            if(k && k<b->count){
                a=&b->keys[k-1]; z=&b->keys[k];
                f=(double)(t-a->ms)/(z->ms-a->ms);
            }else if(rig->period && b->count>1){
                a=&b->keys[b->count-1]; z=&b->keys[0];
                double span=(double)rig->period-a->ms+z->ms;
                if(span>0) f=((double)t-a->ms+(k?0:rig->period))/span;
            }else a=z=&b->keys[k?k-1:0];
        }
        double x=a->x+f*(z->x-a->x),y=a->y+f*(z->y-a->y);
        double turn=normalized_angle((double)z->angle-a->angle);
        if(turn>180) turn-=360;
        double angle=a->angle+turn*f;
        if(pose){
            if(weight<1){
                x=pose[i].x+weight*(x-pose[i].x);
                y=pose[i].y+weight*(y-pose[i].y);
                double arc=normalized_angle(angle-pose[i].angle);
                angle=pose[i].angle+weight*(arc>180?arc-360:arc);
            }
        }
        if(output) output[i]=(LocalPose){x,y,normalized_angle(angle)};
        if(b->parent>=0){
            Bone *p=&rig->bones[b->parent];
            b->x=p->x+p->c*x-p->s*y;
            b->y=p->y+p->s*x+p->c*y;
            angle+=p->angle;
        }else{ b->x=x; b->y=y; }
        b->angle=normalized_angle(angle);
        double rad=b->angle*0.017453292519943295;
        b->c=round(cos(rad)*1e9)/1e9;
        b->s=round(sin(rad)*1e9)/1e9;
    }
}

static void evaluate_rig(Rig *rig){ evaluate_pose(rig,NULL,1,NULL); }

static Rig *ensure_rig(Resource *r){
    if(r->rig) return r->rig;
    if(!make_room(sizeof(Rig)) || !vm_reserve(sizeof(Rig))) return NULL;
    Rig *rig=calloc(1,sizeof *rig);
    if(!rig){ vm_unreserve(sizeof(Rig)); return NULL; }
    r->rig=rig;
    r->bytes+=sizeof(Rig);
    used+=(int)sizeof(Rig);
    pf_memory(used,stream.cached);
    return rig;
}

static int rig_call(ApiId op,const Value *p){
    Resource *r=resource_lookup((int)p[0].i);
    int fail=op==API_console_resources_BonePoint?INT32_MIN:0;
    if(!r || r->kind!=COMPOSITE) return fail;
    Rig *rig=r->rig;
    int i=(int)p[1].i;
    if(op==API_console_resources_Pose){
        int period=(int)p[2].i;
        if(!rig || i<0 || period<0) return 0;
        if(period) for(int j=0;j<BONES;j++){
            Bone *b=&rig->bones[j];
            if(b->count && b->keys[b->count-1].ms>period) return 0;
        }
        if(i==rig->time && period==rig->period) return 1;
        rig->time=i;
        rig->period=period;
    }else if(op==API_console_resources_BindPart){
        if(!rig || (unsigned)i>=PARTS || !composition(r)->parts[i].source) return 0;
        int n=(int)p[2].i;
        if(n<-1 || n>=BONES || (n>=0 && !rig->bones[n].defined) ||
           !bone_range(p[3].i) || !bone_range(p[4].i)) return 0;
        rig->links[i]=(Binding){n+1,(int)p[3].i,(int)p[4].i};
    }else{
        if((unsigned)i>=BONES) return fail;
        if(op==API_console_resources_SetBone){
            int parent=(int)p[2].i;
            if(parent<-1 || parent>=i || (parent>=0 && (!rig || !rig->bones[parent].defined)) ||
               !bone_range(p[3].i) || !bone_range(p[4].i)) return 0;
            rig=ensure_rig(r);
            if(!rig) return 0;
            Bone *b=&rig->bones[i];
            b->defined=true;
            b->parent=parent;
            b->rest=(BoneKey){0,(int)p[3].i,(int)p[4].i,(int)(p[5].i%360)};
        }else{
            if(!rig || !rig->bones[i].defined) return fail;
            Bone *b=&rig->bones[i];
            if(op==API_console_resources_BonePoint){
                if(!bone_range(p[2].i) || !bone_range(p[3].i)) return fail;
                double x=(double)p[2].i,y=(double)p[3].i;
                switch(p[4].i){
                case 0:return (int)round(b->x+b->c*x-b->s*y);
                case 1:return (int)round(b->y+b->s*x+b->c*y);
                case 2:return (int)round(b->angle)%360;
                default:return fail;
                }
            }
            if(op==API_console_resources_ClearBoneKeys) b->count=0;
            else{
                int ms=(int)p[2].i;
                if(ms<0 || (rig->period && ms>rig->period) ||
                   !bone_range(p[3].i) || !bone_range(p[4].i)) return 0;
                int k=0;
                while(k<b->count && b->keys[k].ms<ms) k++;
                if(k==b->count || b->keys[k].ms!=ms){
                    if(b->count==BONE_KEYS) return 0;
                    memmove(b->keys+k+1,b->keys+k,(size_t)(b->count-k)*sizeof(BoneKey));
                    b->count++;
                }
                b->keys[k]=(BoneKey){ms,(int)p[3].i,(int)p[4].i,(int)(p[5].i%360)};
            }
        }
    }
    rig->controlled=false;
    rig->clip=NULL;
    evaluate_rig(rig);
    composition(r)->dirty=1;
    return 1;
}
