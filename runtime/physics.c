// Fixed tick kinematic batches. Only the owner touches Values and VM quotas.
#include "values.h"
#include "raster2d.h"
#include "watchdog.h"
#include <stdlib.h>
#include <limits.h>

enum { MAX_ITEMS=2048, COORD=1000000000, WAVE_SIZE=64 };
typedef struct { int lo[3],hi[3]; } Box;
typedef struct { Box box; int index; } Wall;
typedef struct { int64_t n,d; } Fraction;
typedef struct {
    Box box;
    int velocity[3],normal[3],target,candidates;
    Fraction time;
} Body;
typedef struct {
    Body *bodies;
    const Wall *walls;
    const Box *tree;
    int dims,count;
} World;

static Body *results;
static int result_count,result_dims;
void physics_clear(void){
    if(results){
        vm_unreserve((size_t)result_count*sizeof(Body));
        free(results);
        results=NULL;
    }
    result_count=result_dims=0;
}

static int order(const void *left,const void *right){
    const Wall *a=left,*b=right;
    if(a->box.lo[0]!=b->box.lo[0]) return a->box.lo[0]<b->box.lo[0]?-1:1;
    return a->index-b->index;
}

// Balanced hierarchy over X-sorted leaves. Node bounds include every axis.
static Box build(Box *tree,int node,const Wall *walls,int first,int end,int dims){
    if(end-first==1) return tree[node]=walls[first].box;
    int mid=(first+end)/2;
    Box a=build(tree,node*2,walls,first,mid,dims);
    Box b=build(tree,node*2+1,walls,mid,end,dims);
    for(int k=0;k<dims;k++){
        if(b.lo[k]<a.lo[k]) a.lo[k]=b.lo[k];
        if(b.hi[k]>a.hi[k]) a.hi[k]=b.hi[k];
    }
    return tree[node]=a;
}

// All numerators are differences of bounded coordinates, denominators
// are positive speeds <= COORD. Products fit signed 64 bits.
static int compare(Fraction a,Fraction b){
    int64_t x=a.n*b.d,y=b.n*a.d;
    return (x>y)-(x<y);
}

static void sweep(Body *body,const Wall *wall,int dims){
    body->candidates++;
    Fraction enter={0,1},exit={2,1};
    int axis=-1;
    for(int k=0;k<dims;k++){
        int v=body->velocity[k];
        int64_t low=(int64_t)wall->box.lo[k]-body->box.hi[k];
        int64_t high=(int64_t)wall->box.hi[k]-body->box.lo[k];
        if(!v){
            if(low>=0||high<=0) return;
            continue;
        }
        Fraction a={v>0?low:-high,abs(v)},b={v>0?high:-low,abs(v)};
        int cmp=compare(a,enter);
        if(cmp>0||(cmp==0&&axis<0)){enter=a;axis=k;}
        if(compare(b,exit)<0) exit=b;
        if(compare(exit,enter)<=0||compare(enter,body->time)>0) return;
    }
    if(!compare(enter,body->time)&&body->target>=0&&body->target<wall->index) return;
    body->target=wall->index;
    body->time=enter;
    for(int k=0;k<dims;k++) body->normal[k]=k==axis?(body->velocity[k]>0?-1:1):0;
}

static void query(const World *w,Body *b,const Box *path,int node,int first,int end){
    const Box *box=w->tree+node;
    for(int k=0;k<w->dims;k++)
        if(path->hi[k]<box->lo[k]||path->lo[k]>box->hi[k]) return;
    if(end-first==1){sweep(b,w->walls+first,w->dims);return;}
    int mid=(first+end)/2;
    query(w,b,path,node*2,first,mid);
    query(w,b,path,node*2+1,mid,end);
}

static void advance_body(void *ctx,unsigned index){
    const World *w=ctx;
    Body *b=w->bodies+index;
    Box path=b->box;
    for(int k=0;k<w->dims;k++){
        int v=b->velocity[k];
        if(v<0) path.lo[k]+=v;
        else path.hi[k]+=v;
    }
    if(w->count) query(w,b,&path,1,0,w->count);
    for(int k=0;k<w->dims;k++){
        b->box.lo[k]+=(int)(b->time.n*b->velocity[k]/b->time.d);
        if(b->normal[k]||(b->target>=0&&!b->time.n&&
           !b->normal[0]&&!b->normal[1]&&!b->normal[2])) b->velocity[k]=0;
    }
}

static bool bounded(int64_t v){return v>=-COORD&&v<=COORD;}
static bool decode(Box *box,int *velocity,const Value *p,int dims){
    for(int k=0;k<dims;k++){
        int64_t lo=p[k].i,size=p[k+dims].i,hi=lo+size;
        if(!bounded(lo)||size<=0||!bounded(hi)) return false;
        box->lo[k]=(int)lo;
        box->hi[k]=(int)hi;
        if(velocity){
            int64_t v=p[k+2*dims].i,a=p[k+3*dims].i;
            if(!bounded(v)||!bounded(a)||!bounded(v+a)||
               !bounded(lo+v+a)||!bounded(hi+v+a)) return false;
            velocity[k]=(int)(v+a);
        }
    }
    return true;
}

static int step(const Value *args,int dims){
    const Object *input=args[0].obj,*blocks=args[1].obj;
    int stride=4*dims,span=2*dims;
    if(input->count%stride||blocks->count%span) return -1;
    int n=input->count/stride,m=blocks->count/span;
    if(n>MAX_ITEMS||m>MAX_ITEMS||n*m>1048576) return -1;
    if(watch_native_many((uint64_t)n+m)) return -1;
    size_t scratch=(size_t)m*(sizeof(Wall)+4*sizeof(Box));
    size_t bytes=scratch+(size_t)n*sizeof(Body);
    if(!vm_reserve(bytes)) return -1;
    Body *b=n?calloc(n,sizeof *b):NULL;
    Wall *walls=m?calloc(m,sizeof *walls):NULL;
    Box *tree=m?calloc(4*m,sizeof *tree):NULL;
    bool valid=(!n||b)&&(!m||(walls&&tree));
    for(int i=0;valid&&i<m;i++){
        walls[i].index=i;
        valid=decode(&walls[i].box,NULL,blocks->values+i*span,dims);
    }
    for(int i=0;valid&&i<n;i++){
        b[i].target=-1;
        b[i].time=(Fraction){1,1};
        valid=decode(&b[i].box,b[i].velocity,input->values+i*stride,dims);
    }
    if(valid&&m){
        qsort(walls,m,sizeof *walls,order);
        build(tree,1,walls,0,m,dims);
    }
    for(int i=0;valid&&i<n;i+=WAVE_SIZE){
        if(watch_poll()){valid=false;break;}
        World w={b+i,walls,tree,dims,m};
        unsigned count=(unsigned)(n-i<WAVE_SIZE?n-i:WAVE_SIZE);
        if(count<4) for(unsigned j=0;j<count;j++) advance_body(&w,j);
        else vm_tiles_kind(advance_body,&w,count,PF_PHYSICS);
    }
    free(tree);
    free(walls);
    if(!valid||watch_poll()){free(b);vm_unreserve(bytes);return -1;}
    vm_unreserve(scratch);
    physics_clear();
    results=b;
    result_count=n;
    result_dims=dims;
    return n;
}

int physics_call(ApiId id,const Value *args){
    if(id==API_console_physics_Clear){physics_clear();return 1;}
    if(id==API_console_physics_Step2D||id==API_console_physics_Step3D)
        return step(args,id==API_console_physics_Step2D?2:3);
    int index=(int)args[0].i;
    if(index<0||index>=result_count) return INT32_MIN;
    const Body *b=results+index;
    if(id==API_console_physics_Target) return b->target;
    if(id==API_console_physics_Time) return (int)(b->time.n*1000000/b->time.d);
    if(id==API_console_physics_Candidates) return b->candidates;
    int axis=(int)args[1].i;
    if(axis<0||axis>=result_dims) return INT32_MIN;
    if(id==API_console_physics_Position) return b->box.lo[axis];
    if(id==API_console_physics_Velocity) return b->velocity[axis];
    return b->normal[axis];
}
