// Immutable tile snapshots and bounded NPC batches. Only the VM owner
// manages handles, references and heap reservations. Jobs never see Values.
#include "values.h"
#include "background.h"
#include "watchdog.h"
#include <stdlib.h>
#include <string.h>

enum { CELLS=1024, SLOTS=32, AGENTS=128 };
typedef struct {
    int id,refs,width,count,wall;
    unsigned char cells[];
} Snapshot;
typedef struct {
    Background work;
    const Snapshot *world;
    int start,target,radius,patrol;
    int decision,status,length;
    uint16_t route[CELLS];
} Agent;
typedef struct {
    int id,count;
    bool cancelled;
    Snapshot *world;
    Agent agents[];
} Plan;

static Snapshot *worlds[SLOTS];
static Plan *plans[SLOTS];
static int sequence,active;

static Snapshot *world_lookup(int id){
    for(int i=0;i<SLOTS;i++) if(worlds[i]&&worlds[i]->id==id) return worlds[i];
    return NULL;
}
static void unpin(Snapshot *w){
    if(!--w->refs){
        vm_unreserve(sizeof *w+w->count);
        free(w);
    }
}
static int world_snapshot(const Value *a){
    int width=(int)a[0].i,height=(int)a[1].i,wall=(int)a[2].i;
    if(width<1||width>128||height<1||height>128||wall<0||wall>255) return 0;
    int n=width*height,slot=0;
    const Object *source=a[3].obj;
    if(n>CELLS||source->bytes-sizeof(Object)!=(size_t)n) return 0;
    while(slot<SLOTS&&worlds[slot]) slot++;
    size_t bytes=sizeof(Snapshot)+n;
    if(slot==SLOTS||sequence==INT32_MAX||!vm_reserve(bytes)) return 0;
    Snapshot *w=malloc(bytes);
    if(!w){vm_unreserve(bytes);return 0;}
    *w=(Snapshot){++sequence,1,width,n,wall};
    memcpy(w->cells,source+1,n);
    worlds[slot]=w;
    return w->id;
}

static int distance(int a,int b,int width){
    return abs(a%width-b%width)+abs(a/width-b/width);
}

// Tournament tree: choose by (g+h, h, cell), as in Navigation.sun.
// A consistent Manhattan heuristic permits closing each cell once.
typedef struct {
    uint32_t ranks[2*CELLS];
    uint16_t cost[CELLS],parent[CELLS];
    int base;
} Search;

static void update(Search *s,int cell,uint32_t rank){
    int i=s->base+cell;
    s->ranks[i]=rank;
    while(i>1){
        i/=2;
        uint32_t a=s->ranks[2*i],b=s->ranks[2*i+1];
        s->ranks[i]=a<b?a:b;
    }
}

static bool navigate(Background *work){
    Agent *a=(Agent *)work;
    const Snapshot *w=a->world;
    int start=a->start,width=w->width,n=w->count;
    bool chase=distance(start,a->target,width)<=a->radius;
    int goal=chase?a->target:a->patrol;
    a->decision=chase?1:goal<0?0:2;
    if(goal<0) goal=start;
    if(w->cells[start]==w->wall||w->cells[goal]==w->wall){
        a->status=-2;
        return true;
    }
    Search s;
    s.base=1;
    while(s.base<n) s.base*=2;
    memset(s.ranks,0xff,2*s.base*sizeof *s.ranks);
    memset(s.cost,0xff,n*sizeof *s.cost);
    s.cost[start]=0;
    update(&s,start,(uint32_t)start);
    while(s.ranks[1]!=UINT32_MAX){
        if(sync_load(&work->cancel)) return false;
        int cell=(int)(s.ranks[1]%CELLS);
        if(cell==goal){
            a->length=s.cost[cell]+1;
            for(int i=a->length-1;i>=0;i--){
                a->route[i]=(uint16_t)cell;
                if(i) cell=s.parent[cell];
            }
            a->status=1;
            return true;
        }
        update(&s,cell,UINT32_MAX);
        int col=cell%width;
        int adjacent[]={cell-width,col?cell-1:-1,col+1<width?cell+1:-1,cell+width};
        int cost=s.cost[cell]+1;
        for(int i=0;i<4;i++){
            int next=adjacent[i];
            if(next<0||next>=n||w->cells[next]==w->wall||cost>=s.cost[next]) continue;
            int h=distance(next,goal,width);
            s.cost[next]=(uint16_t)cost;
            s.parent[next]=(uint16_t)cell;
            update(&s,next,(uint32_t)(((cost+h)*256+h)*CELLS+next));
        }
    }
    a->status=2;
    return true;
}

static void stop(Plan *p,int started){
    for(int i=0;i<started;i++) sync_store(&p->agents[i].work.cancel,1);
    for(int i=0;i<started;i++) background_finish(&p->agents[i].work,false);
    p->cancelled=true;
}

static void dispose(Plan *p){
    if(!p->cancelled) stop(p,p->count);
    active-=p->count;
    unpin(p->world);
    vm_unreserve(sizeof *p+p->count*sizeof(Agent));
    free(p);
}

void navigation_clear(void){
    for(int i=0;i<SLOTS;i++){
        if(plans[i]){dispose(plans[i]);plans[i]=NULL;}
        if(worlds[i]){unpin(worlds[i]);worlds[i]=NULL;}
    }
}

static int submit(const Value *args,bool batch){
    Snapshot *w=world_lookup((int)args[0].i);
    if(!w||sequence==INT32_MAX) return 0;
    const Object *list=batch?args[1].obj:NULL;
    int count=batch?list->count/4:1,slot=0;
    if(count<1||count>AGENTS-active||(batch&&list->count%4)) return 0;
    while(slot<SLOTS&&plans[slot]) slot++;
    if(slot==SLOTS||watch_native_many((uint64_t)count*w->count)) return 0;
    size_t bytes=sizeof(Plan)+count*sizeof(Agent);
    if(!vm_reserve(bytes)) return 0;
    Plan *p=calloc(1,bytes);
    if(!p){vm_unreserve(bytes);return 0;}
    // Validate the entire input before allowing any worker to start.
    for(int i=0;i<count;i++){
        const Value *v=batch?list->values+4*i:args+1;
        Agent *a=p->agents+i;
        a->start=(int)v[0].i;
        a->target=(int)v[1].i;
        a->radius=batch?(int)v[2].i:CELLS;
        a->patrol=batch?(int)v[3].i:-1;
        if(a->start<0||a->start>=w->count||a->target<0||a->target>=w->count||
           a->radius<0||a->patrol< -1||a->patrol>=w->count){
            free(p);vm_unreserve(bytes);return 0;
        }
        a->world=w;
        a->work.kind=PF_PATH;
        a->work.prepare=navigate;
    }
    p->world=w;
    w->refs++;
    p->count=count;
    active+=count;
    for(int i=0;i<count;i++){
        if(watch_poll()||!background_start(&p->agents[i].work)){
            stop(p,i);
            dispose(p);
            return 0;
        }
    }
    plans[slot]=p;
    return p->id=++sequence;
}

int navigation_call(ApiId op,const Value *args){
    if(op==API_console_navigation_Snapshot) return world_snapshot(args);
    if(op==API_console_navigation_PathAsync||op==API_console_navigation_Plan)
        return submit(args,op==API_console_navigation_Plan);
    int id=(int)args[0].i;
    if(op==API_console_navigation_Cell){
        Snapshot *w=world_lookup(id);
        int cell=(int)args[1].i;
        return w&&cell>=0&&cell<w->count?w->cells[cell]:-1;
    }
    for(int i=0;i<SLOTS;i++){
        if(op==API_console_navigation_Release&&worlds[i]&&worlds[i]->id==id){
            unpin(worlds[i]);worlds[i]=NULL;return 1;
        }
        Plan *p=plans[i];
        if(!p||p->id!=id) continue;
        if(op==API_console_navigation_Release){
            dispose(p);plans[i]=NULL;return 1;
        }
        if(op==API_console_navigation_Cancel){
            if(p->cancelled) return 0;
            stop(p,p->count);return 1;
        }
        int index=(int)args[1].i;
        if(index<0||index>=p->count) return -1;
        Agent *a=p->agents+index;
        if(op==API_console_navigation_Await) background_finish(&a->work,false);
        unsigned state=sync_load(&a->work.state);
        if(op==API_console_navigation_Status||op==API_console_navigation_Await)
            return p->cancelled||state==BG_FAILED?-3:state==BG_PENDING?0:a->status;
        if(p->cancelled||state!=BG_READY) return -1;
        if(op==API_console_navigation_Decision) return a->decision;
        if(op==API_console_navigation_Length) return a->length;
        if(op==API_console_navigation_At){
            int k=(int)args[2].i;
            return k>=0&&k<a->length?a->route[k]:-1;
        }
        if(op==API_console_navigation_Next){
            Snapshot *w=world_lookup((int)args[2].i);
            int current=(int)args[3].i;
            if(!w||w->width!=p->world->width||w->count!=p->world->count||
               current<0||current>=w->count||w->cells[current]==w->wall) return -1;
            for(int j=0;j<a->length;j++) if(a->route[j]==current){
                int next=j+1<a->length?a->route[j+1]:current;
                return w->cells[next]==w->wall?-1:next;
            }
        }
        return -1;
    }
    return op==API_console_navigation_Release||op==API_console_navigation_Cancel?0:-1;
}
