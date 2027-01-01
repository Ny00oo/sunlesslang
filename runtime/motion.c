// Owner snapshots inputs, workers compute disjoint slots, owner publishes after join.
#include "values.h"
#include "raster2d.h"
#include "watchdog.h"
#include <stdlib.h>
#include <limits.h>

enum { TRACKS=4096, BURSTS=512, GROUP=8, WAVE=512 };
typedef struct {
    int duration,mode,phase,paused,frames,from,to;
    int out[5]; // phase, tick, frame, linear value, boundary crossings
} Track;
typedef struct {
    int x,y,mode,seed,count,life,age;
    int out[3]; // age, live count, expired this step
    int sparks[32][6];
} Burst;
typedef struct {
    Track *tracks;
    Burst *bursts;
    int n,m,steps,base;
    size_t bytes;
} Batch;
static Batch current;

static void discard(Batch *b){
    free(b->tracks);
    free(b->bursts);
    if(b->bytes) vm_unreserve(b->bytes);
    *b=(Batch){0};
}
void motion_clear(void){discard(&current);}

static void animate(Track *p,int steps){
    int d=p->duration;
    int64_t time=(int64_t)p->phase+(p->paused?0:steps);
    int period=p->mode==2?2*d:d;
    int phase=p->mode?(int)(time%period):(time>d?d:(int)time);
    int tick=phase>d?period-phase:phase;
    p->out[0]=phase;
    p->out[1]=tick;
    p->out[2]=tick==d?p->frames-1:(int)((int64_t)tick*p->frames/d);
    p->out[3]=(int)(p->from+((int64_t)p->to-p->from)*tick/d);
    p->out[4]=p->mode?(int)(time/d-p->phase/d):(p->phase<d&&phase==d);
}

// Same fixed-point sine and seed schedule as engine/src/Effects.sun.
static int sine(int a){
    a%=360;
    int t=a%180,q=t*(180-t);
    return (a<180?4000:-4000)*q/(40500-q);
}
static void position(const Burst *b,int i,int t,int *xy){
    int noise=(b->seed*53+i*137)%997;
    int gravity=t*t/40;
    if(b->mode==1){
        xy[0]=b->x+t*(noise%41-20)/10;
        xy[1]=b->y+gravity-t*(30+noise%31)/10;
        return;
    }
    int angle=b->seed+i*360/b->count;
    int r=t*(60+noise%100)/b->life;
    int y=b->y;
    if(b->mode==2){r+=8;angle+=4*t;}
    else y+=gravity/3;
    if(y>1000000) y=1000000;
    xy[0]=b->x+r*sine(angle+90)/1000;
    xy[1]=y+r*sine(angle)/1000;
}
static void emit(Burst *b,int steps){
    int left=b->life-b->age;
    if(steps>=left){
        b->out[0]=b->life;
        b->out[2]=left>0;
        return;
    }
    int t=b->age+steps,light=255*(b->life-t)/b->life;
    b->out[0]=t;
    b->out[1]=b->count;
    for(int i=0;i<b->count;i++){
        int *s=b->sparks[i];
        position(b,i,t,s);
        position(b,i,t>2?t-2:0,s+2);
        s[4]=1+light/100;
        s[5]=light;
    }
}
static void advance_group(void *ctx,unsigned group){
    const Batch *b=ctx;
    int start=b->base+(int)group*GROUP;
    for(int i=start;i<start+GROUP&&i<b->n+b->m;i++){
        if(i<b->n) animate(b->tracks+i,b->steps);
        else emit(b->bursts+i-b->n,b->steps);
    }
}
static bool decode_track(Track *p,const Value *v){
    *p=(Track){.duration=(int)v[0].i,.mode=(int)v[1].i,.phase=(int)v[2].i,
        .paused=(int)v[3].i,.frames=(int)v[4].i,.from=(int)v[5].i,.to=(int)v[6].i};
    return p->duration>=1&&p->duration<=1000000&&p->mode>=0&&p->mode<=2&&
        p->phase>=0&&(p->mode?p->phase<p->mode*p->duration:p->phase<=p->duration)&&
        (p->paused==0||p->paused==1)&&p->frames>0&&p->frames<=1000000&&
        p->from!=INT32_MIN&&p->to!=INT32_MIN;
}
static bool decode_burst(Burst *b,const Value *v){
    b->x=(int)v[0].i;b->y=(int)v[1].i;b->mode=(int)v[2].i;
    b->seed=((int)v[3].i%997+997)%997;
    b->count=(int)v[4].i;b->life=(int)v[5].i;b->age=(int)v[6].i;
    return b->x>=-1000000&&b->x<=1000000&&b->y>=-1000000&&b->y<=1000000&&
        b->mode>=0&&b->mode<=2&&b->count>=1&&b->count<=32&&
        b->life>=1&&b->life<=240&&b->age>=0&&b->age<=b->life;
}
static int step(const Value *args){
    const Object *t=args[1].obj,*s=args[2].obj;
    if(args[0].i<0||t->count%7||s->count%7||t->count>7*TRACKS||s->count>7*BURSTS) return -1;
    Batch b={.n=t->count/7,.m=s->count/7,.steps=(int)args[0].i};
    int total=b.n+b.m;
    if(watch_native_many((uint64_t)total+32u*b.m)) return -1;
    b.bytes=b.n*sizeof(Track)+b.m*sizeof(Burst);
    if(b.bytes&&!vm_reserve(b.bytes)) return -1;
    if(b.n) b.tracks=calloc(b.n,sizeof(Track));
    if(b.m) b.bursts=calloc(b.m,sizeof(Burst));
    if((b.n&&!b.tracks)||(b.m&&!b.bursts)) goto fail;
    for(int i=0;i<b.n;i++) if(!decode_track(b.tracks+i,t->values+i*7)) goto fail;
    for(int i=0;i<b.m;i++) if(!decode_burst(b.bursts+i,s->values+i*7)) goto fail;
    for(b.base=0;b.base<total;b.base+=WAVE){
        if(watch_poll()) goto fail;
        int n=total-b.base;
        if(n>WAVE) n=WAVE;
        vm_tiles_kind(advance_group,&b,(unsigned)(n+GROUP-1)/GROUP,PF_MOTION);
    }
    if(watch_poll()) goto fail;
    motion_clear();
    current=b;
    return total;
fail:
    discard(&b);
    return -1;
}

int motion_call(ApiId id,const Value *args){
    if(id==API_console_motion_Clear){motion_clear();return 1;}
    if(id==API_console_motion_Step) return step(args);
    int i=(int)args[0].i,j=(int)args[1].i;
    if(i<0||j<0) return INT32_MIN;
    if(id==API_console_motion_Track)
        return i<current.n&&j<5?current.tracks[i].out[j]:INT32_MIN;
    if(i>=current.m) return INT32_MIN;
    const Burst *b=current.bursts+i;
    if(id==API_console_motion_Burst) return j<3?b->out[j]:INT32_MIN;
    int k=(int)args[2].i;
    return j<b->out[1]&&k>=0&&k<6?b->sparks[j][k]:INT32_MIN;
}
