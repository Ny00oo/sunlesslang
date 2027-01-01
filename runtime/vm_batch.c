/* Isolated, verified scalar SLB calls. Only the owner inspects module globals.
   A context owns its frames, PC, counters, result and trap across the whole job. */
#include "vm.h"
#include "vm_i32.h"
#include "watchdog.h"
#include "jobs.h"
#include "values.h"
#include "cpu.h"
#include "thread_pool.h"
#include "sync.h"
#include "background.h"
#include "raster2d.h"
#include "sync_internal.h"
#include <errno.h>
#include <inttypes.h>

enum { BATCH_MAX=32, BATCH_STEPS=16000000 };
typedef struct { int start,stop,params,count; } ScalarFn;
typedef struct {
    ScalarFn fn[OPS];
    int entry;
    unsigned depth,steps;
    uint64_t start_ms,timeout;
    SyncAtomic cancelled;
    Ins ins[];
} Program;
typedef struct {
    int pc,sp,fn;
    int32_t locals[LOCALS],stack[STACK];
} ScalarFrame;
typedef struct {
    ScalarFrame *frames;
    int32_t input,result;
    unsigned steps,peak;
    const char *error;
} Context;
typedef struct {
    const Program *program;
    Context items[BATCH_MAX];
} Batch;

/* Check every reachable function, even calls in branches not taken by the
   current inputs. Unrelated game/host functions never become callable. */
static bool batch_snapshot(Program *p,const char *name){
    int queue[OPS],end=0;
    bool seen[OPS]={false};
    for(int i=0;i<nfn;i++){
        if(strcmp(functions[i].name,name)) continue;
        if(end||functions[i].params!=1||functions[i].types[0]!=Int||functions[i].out!=Int)
            return false;
        seen[i]=true;
        queue[end++]=i;
    }
    if(!end) return false;
    p->entry=queue[0];
    for(int k=0;k<end;k++){
        int id=queue[k];
        const Function *f=&functions[id];
        if(f->fx||f->reads!=f->params||f->out<Int||f->out>Unit) return false;
        for(int i=0;i<f->count;i++)
            if(f->types[i]<Int||f->types[i]>Unit) return false;
        p->fn[id]=(ScalarFn){f->start,f->stop,f->params,f->count};
        for(int i=f->start;i<f->stop;i++){
            Ins x=code[i];
            if((unsigned)x.code>RET&&x.code!=MOVE&&x.code!=CLEAR) return false;
            if(x.code==CALL&&!seen[x.arg]){
                seen[x.arg]=true;
                queue[end++]=x.arg;
            }
            p->ins[i]=x;
        }
    }
    return true;
}

static const char *interpret(const Program *p,Context *c){
    unsigned depth=0;
    c->peak=1;
    ScalarFrame *base=c->frames;
    base->fn=p->entry;
    base->pc=p->fn[p->entry].start;
    base->locals[0]=c->input;
    while(c->steps<p->steps){
        if(!(c->steps%256)&&sync_load(&p->cancelled)) return "cancelled";
        if(p->timeout&&!(c->steps%256)){
            uint64_t now;
            if(!watch_now_ms(&now)||now-p->start_ms>=p->timeout) return "timeout";
        }
        ScalarFrame *f=base+depth;
        const ScalarFn *fn=p->fn+f->fn;
        if(f->pc<fn->start||f->pc>=fn->stop) return "invalid";
        Ins x=p->ins[f->pc++];
        c->steps++;
        int a=x.arg;
        int32_t *s=f->stack;
        /* verify() proves operand heights, local indices and branch targets
           before the immutable program is published to the scheduler. */
        switch(x.code){
            case ICON:case BCON:case UCON:s[f->sp++]=a;break;
            case LOAD:case MOVE:
                s[f->sp++]=f->locals[a];
                if(x.code==MOVE) f->locals[a]=0;
                break;
            case STORE:f->locals[a]=s[--f->sp];break;
            case CLEAR:f->locals[a]=0;break;
            case JMP:f->pc=a;break;
            case JZ:if(!s[--f->sp]) f->pc=a;break;
            case CALL:{
                if(depth+1>=p->depth) return "frames";
                ScalarFrame *g=base+(++depth);
                if(c->peak<depth+1) c->peak=depth+1;
                const ScalarFn *callee=p->fn+a;
                g->fn=a;
                g->pc=callee->start;
                g->sp=0;
                f->sp-=callee->params;
                memset(g->locals,0,sizeof(int32_t)*(size_t)callee->count);
                memcpy(g->locals,s+f->sp,sizeof(int32_t)*(size_t)callee->params);
                break;
            }
            case RET:
                if(!depth){c->result=s[0];return NULL;}
                f=base+(--depth);
                f->stack[f->sp++]=s[0];
                break;
            case NOT:s[f->sp-1]=!s[f->sp-1];break;
            default:{
                int32_t right=s[--f->sp],left=x.code==NEG?0:s[--f->sp],out;
                switch(vm_i32(x.code,left,right,&out)){
                    case I32_ZERO:return "division_by_zero";
                    case I32_OVERFLOW:return "overflow";
                    case I32_INVALID:return "invalid";
                }
                s[f->sp++]=out;
            }
        }
    }
    return "steps";
}

static void invoke(void *data,unsigned id,unsigned lane){
    (void)lane;
    Batch *batch=data;
    Context *c=batch->items+id;
    c->error=interpret(batch->program,c);
}

static bool parse_i32(const char *text,int32_t *out){
    const char *digits=text+(*text=='-');
    if(!*digits||digits[strspn(digits,"0123456789")]) return false;
    errno=0;
    intmax_t n=strtoimax(text,NULL,10);
    if(errno||n<INT32_MIN||n>INT32_MAX) return false;
    *out=(int32_t)n;
    return true;
}

int vm_batch(int argc,char **argv){
    if(argc<2||argc>BATCH_MAX+1||!vm_frame_limit||vm_frame_limit>FRAMES||
       !instruction_limit||instruction_limit>STEPS) return 2;
    unsigned count=(unsigned)argc-1;
    Batch batch={0};
    Job tasks[BATCH_MAX];
    for(unsigned i=0;i<count;i++){
        if(!parse_i32(argv[i+1],&batch.items[i].input)) return 2;
        tasks[i]=(Job){invoke,JOB_NORMAL,NULL,0};
    }
    size_t image=sizeof(Program)+(size_t)nc*sizeof(Ins);
    size_t frames=(size_t)count*vm_frame_limit;
    size_t bytes=image+frames*sizeof(ScalarFrame)+sizeof batch+sizeof tasks;
    if(bytes>heap_limit){
        fputs("vm-batch: context memory limit exceeded\n",stderr);
        return 4;
    }
    Program *p=calloc(1,image);
    if(!p) return 4;
    atomic_init(&p->cancelled,0);
    if(!batch_snapshot(p,argv[0])){
        fputs("vm-batch: expected a pure scalar I32 -> I32 entry\n",stderr);
        free(p);
        return 3;
    }
    p->depth=vm_frame_limit;
    p->steps=(unsigned)instruction_limit;
    if(p->steps>BATCH_STEPS/count) p->steps=BATCH_STEPS/count;
    p->timeout=vm_timeout_ms;
    ScalarFrame *arena=calloc(frames,sizeof *arena);
    if(!arena){free(p);return 4;}
    for(unsigned i=0;i<count;i++) batch.items[i].frames=arena+(size_t)i*p->depth;
    batch.program=p;
    JobStats stats;
    int status=4;
    if((!p->timeout||watch_now_ms(&p->start_ms))&&jobs_run(tasks,count,&batch,&stats)==JOB_OK){
        printf("{\"threads\":%u,\"active_lanes\":%u,\"context_bytes\":%zu,"
               "\"steps_per_context\":%u,\"results\":[",stats.width,stats.active_lanes,bytes,p->steps);
        status=0;
        for(unsigned i=0;i<count;i++){
            const Context *c=batch.items+i;
            printf("%s{\"input\":%" PRId32 ",\"steps\":%u,\"peak_frames\":%u,",
                   i?",":"",c->input,c->steps,c->peak);
            if(c->error){printf("\"error\":\"%s\"}",c->error);status=4;}
            else printf("\"value\":%" PRId32 "}",c->result);
        }
        puts("]}");
    }
    free(arena);
    free(p);
    return status;
}

/* The guest owns opaque tickets. Workers see only copied scalar inputs and
   the immutable program, never a Value, guest heap pointer or host grant. */
typedef struct {
    Program *image;
    ScalarFrame *arena;
    Context items[BATCH_MAX];
    int status[BATCH_MAX];
    unsigned count,next,running;
    uint64_t queued;
    size_t bytes;
    int id;
} Ticket;

static struct {
    Gate gate;
    ThreadPool *pool;
    Background *first,*last;
    RasterWork draw;
    void *canvas;
    SyncAtomic next_tile;
    unsigned tiles,drawing;
    PfKind kind;
    uint64_t queued;
    bool prefer_load;
    Ticket *tickets[BATCH_MAX];
    bool registered[OPS],open,stopping;
    unsigned contexts;
    int sequence;
} parallel;

static void lock_parallel(void){
    uint64_t start=pf_now();
    enter(&parallel.gate);
    if(pf_enabled) pf_wait(PF_GATE,start);
}
static void wait_parallel(PfWait reason){
    uint64_t start=pf_now();
    sleep_until_ready(&parallel.gate);
    if(pf_enabled) pf_wait(reason,start);
}
static int outcome(const char *error){
    if(!error) return 1;
    if(!strcmp(error,"steps")) return -3;
    if(!strcmp(error,"frames")) return -4;
    if(!strcmp(error,"overflow")) return -5;
    if(!strcmp(error,"division_by_zero")) return -6;
    if(!strcmp(error,"timeout")) return -7;
    return -8;
}

/* Gate held on entry and return. A running claim pins the ticket until the
   completion has been published, even if the owner cancels it meanwhile. */
static void run_next(Ticket *t){
    unsigned i=t->next++;
    t->running++;
    leave(&parallel.gate);
    uint64_t start=pf_now();
    const char *error=interpret(t->image,&t->items[i]);
    if(pf_enabled) pf_task(PF_JOB,t->queued,start);
    lock_parallel();
    if(!sync_load(&t->image->cancelled)) t->status[i]=outcome(error);
    t->running--;
    notify(&parallel.gate);
}

// Same gate and worker budget for resource preparation and guest jobs.
static void prepare_next(void){
    Background *w=parallel.first;
    parallel.first=w->next;
    if(!parallel.first) parallel.last=NULL;
    leave(&parallel.gate);
    uint64_t start=pf_now();
    bool ok=!sync_load(&w->cancel)&&w->prepare(w);
    if(pf_enabled) pf_task(w->kind,w->queued,start);
    lock_parallel();
    sync_store(&w->state,ok?BG_READY:BG_FAILED);
    notify(&parallel.gate);
}

// The owner publishes one bounded wave at a time under the existing gate.
// Only the counter is shared while rendering. No gate acquisition per pixel.
static void tile(RasterWork work,void *ctx,unsigned index,PfKind kind,uint64_t queued){
    uint64_t start=pf_now();
    work(ctx,index);
    if(pf_enabled) pf_task(kind,queued,start);
}
static void draw_wave(bool owner){
    parallel.drawing++;
    leave(&parallel.gate);
    if(owner) tile(parallel.draw,parallel.canvas,0,parallel.kind,parallel.queued);
    for(;;){
        unsigned index=sync_add(&parallel.next_tile,1);
        if(index>=parallel.tiles) break;
        tile(parallel.draw,parallel.canvas,index,parallel.kind,parallel.queued);
    }
    lock_parallel();
    if(!--parallel.drawing) notify(&parallel.gate);
}

static void serve(void *unused,unsigned lane,unsigned count){
    (void)unused;(void)count;
    pf_lane_begin(lane);
    lock_parallel();
    while(!parallel.stopping){
        if(parallel.draw&&sync_load(&parallel.next_tile)<parallel.tiles){
            draw_wave(false);
            continue;
        }
        Ticket *oldest=NULL;
        for(unsigned i=0;i<BATCH_MAX;i++){
            Ticket *t=parallel.tickets[i];
            if(t&&t->next<t->count&&(!oldest||t->id<oldest->id)) oldest=t;
        }
        if(parallel.first&&(!oldest||parallel.prefer_load)){
            parallel.prefer_load=false;
            prepare_next();
        }else if(oldest){
            parallel.prefer_load=true;
            run_next(oldest);
        }
        else wait_parallel(PF_IDLE);
    }
    leave(&parallel.gate);
    pf_lane_end();
}

static bool open_parallel(void){
    if(parallel.open) return true;
    if(!gate_init(&parallel.gate)) return false;
    parallel.open=true;
    parallel.sequence=OPS;
    parallel.pool=pool_start(cpu_current()->threads);
    if(parallel.pool&&!pool_begin(parallel.pool,serve,NULL)) pool_stop(&parallel.pool);
    return true;
}

void vm_tiles(RasterWork work,void *ctx,unsigned count){
    vm_tiles_kind(work,ctx,count,PF_RENDER);
}
void vm_tiles_kind(RasterWork work,void *ctx,unsigned count,PfKind kind){
    if(!count) return;
    if(count==1||cpu_current()->threads<2||!open_parallel()||!parallel.pool){
        uint64_t queued=pf_now();
        for(unsigned i=0;i<count;i++) tile(work,ctx,i,kind,queued);
        return;
    }
    lock_parallel();
    parallel.draw=work;
    parallel.canvas=ctx;
    parallel.tiles=count;
    parallel.kind=kind;
    parallel.queued=pf_now();
    atomic_init(&parallel.next_tile,1);
    notify(&parallel.gate);
    draw_wave(true);
    while(parallel.drawing) wait_parallel(PF_JOIN);
    parallel.draw=NULL;
    parallel.canvas=NULL;
    leave(&parallel.gate);
}

bool background_start(Background *w){
    if(!open_parallel()) return false;
    atomic_init(&w->state,BG_PENDING);
    atomic_init(&w->cancel,0);
    w->next=NULL;
    lock_parallel();
    w->queued=pf_now();
    if(parallel.last) parallel.last->next=w;
    else parallel.first=w;
    parallel.last=w;
    if(parallel.pool) notify(&parallel.gate);
    else prepare_next();
    leave(&parallel.gate);
    return true;
}

void background_finish(Background *w,bool cancel){
    if(cancel) sync_store(&w->cancel,1);
    lock_parallel();
    while(sync_load(&w->state)==BG_PENDING) wait_parallel(PF_BACKGROUND);
    leave(&parallel.gate);
}

static void cancel_ticket(Ticket *t){
    sync_store(&t->image->cancelled,1);
    t->next=t->count;
    for(unsigned i=0;i<t->count;i++) t->status[i]=-2;
    notify(&parallel.gate);
}

static void retire(unsigned slot){
    Ticket *t=parallel.tickets[slot];
    cancel_ticket(t);
    parallel.tickets[slot]=NULL;
    while(t->running) wait_parallel(PF_AWAIT);
    parallel.contexts-=t->count;
    vm_unreserve(t->bytes);
    free(t->image);
    free(t->arena);
    free(t);
}

void parallel_close(void){
    if(!parallel.open) return;
    lock_parallel();
    parallel.stopping=true;
    for(unsigned i=0;i<BATCH_MAX;i++)
        if(parallel.tickets[i]) cancel_ticket(parallel.tickets[i]);
    notify(&parallel.gate);
    leave(&parallel.gate);
    if(parallel.pool){
        if(!pool_join(parallel.pool)||!pool_stop(&parallel.pool)) abort();
    }
    lock_parallel();
    for(unsigned i=0;i<BATCH_MAX;i++)
        if(parallel.tickets[i]) retire(i);
    leave(&parallel.gate);
    gate_free(&parallel.gate);
    memset(&parallel,0,sizeof parallel);
}

static int register_job(Value name){
    size_t n=name.obj->bytes-sizeof(Object)-1;
    if(!n||n>=NAMECAP) return 0;
    char symbol[NAMECAP];
    memcpy(symbol,name.obj+1,n);
    if(memchr(symbol,0,n)) return 0;
    symbol[n]=0;
    size_t bytes=sizeof(Program)+(size_t)nc*sizeof(Ins);
    if(!vm_reserve(bytes)) return 0;
    Program *p=calloc(1,bytes);
    int id=p&&batch_snapshot(p,symbol)?p->entry+1:0;
    free(p);
    vm_unreserve(bytes);
    if(!id||!open_parallel()) return 0;
    parallel.registered[id-1]=true;
    return id;
}

static int submit(ApiId op,const Value *args,uint64_t *steps,uint64_t limit){
    int job=(int)args[0].i;
    if(!parallel.open||job<1||job>nfn||!parallel.registered[job-1]||
       parallel.sequence==INT32_MAX) return 0;
    bool list=op==API_console_parallel_Parallel;
    unsigned n=list?(unsigned)args[2].obj->count:1;
    unsigned budget=(unsigned)args[list?1:2].i;
    if(!n||n>BATCH_MAX-parallel.contexts||!budget||budget>STEPS) return 0;
    uint64_t cost=(uint64_t)n*budget;
    if(cost>BATCH_STEPS||(limit&&cost>=limit-*steps)||cost>=UINT64_MAX-*steps) return 0;
    size_t image=sizeof(Program)+(size_t)nc*sizeof(Ins);
    size_t frames=(size_t)n*vm_frame_limit;
    size_t bytes=sizeof(Ticket)+image+frames*sizeof(ScalarFrame);
    if(!vm_frame_limit||vm_frame_limit>FRAMES||bytes>32u*1024*1024||!vm_reserve(bytes)) return 0;
    Ticket *t=calloc(1,sizeof *t);
    Program *p=calloc(1,image);
    ScalarFrame *arena=calloc(frames,sizeof *arena);
    if(!t||!p||!arena||!batch_snapshot(p,functions[job-1].name)||
       (vm_timeout_ms&&!watch_now_ms(&p->start_ms))){
        free(arena);free(p);free(t);vm_unreserve(bytes);
        return 0;
    }
    atomic_init(&p->cancelled,0);
    p->depth=vm_frame_limit;
    p->steps=budget;
    p->timeout=vm_timeout_ms;
    t->image=p;
    t->arena=arena;
    t->bytes=bytes;
    t->count=n;
    t->id=++parallel.sequence;
    for(unsigned i=0;i<n;i++){
        t->items[i].input=(int32_t)(list?args[2].obj->values[i].i:args[1].i);
        t->items[i].frames=arena+(size_t)i*p->depth;
    }
    *steps+=cost;
    lock_parallel();
    unsigned slot=0;
    while(parallel.tickets[slot]) slot++;
    t->queued=pf_now();
    parallel.tickets[slot]=t;
    parallel.contexts+=n;
    notify(&parallel.gate);
    /* Serial fallback completes before returning, so polling also works. */
    if(!parallel.pool) while(t->next<t->count) run_next(t);
    leave(&parallel.gate);
    return t->id;
}

int parallel_call(ApiId op,const Value *args,uint64_t *steps,uint64_t limit){
    if(op==API_console_parallel_Job) return register_job(args[0]);
    if(op==API_console_parallel_Async||op==API_console_parallel_Parallel)
        return submit(op,args,steps,limit);
    int result=op==API_console_parallel_Status?-1:0;
    if(!parallel.open) return result;
    lock_parallel();
    for(unsigned slot=0;slot<BATCH_MAX;slot++){
        Ticket *t=parallel.tickets[slot];
        if(!t||t->id!=args[0].i) continue;
        if(op==API_console_parallel_Release){
            retire(slot);
            result=1;
        }else if(op==API_console_parallel_Cancel){
            cancel_ticket(t);
            result=1;
        }else{
            unsigned i=(unsigned)args[1].i;
            if(i<t->count){
                if(op==API_console_parallel_Status) result=t->status[i];
                else if(op==API_console_parallel_Await){
                    while(!t->status[i]){
                        if(t->next<t->count) run_next(t);
                        else wait_parallel(PF_AWAIT);
                    }
                    if(t->status[i]==1) result=t->items[i].result;
                }
            }
        }
        break;
    }
    leave(&parallel.gate);
    return result;
}

#ifdef SUNLESS_THREAD_BENCH
unsigned benchmark_pool_width(void){return pool_width(parallel.pool);}
#endif
