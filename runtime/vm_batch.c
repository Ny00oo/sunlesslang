/* Isolated, verified scalar SLB calls. Only the owner inspects module globals.
   A context owns its frames, PC, counters, result and trap across the whole job. */
#include "vm.h"
#include "vm_i32.h"
#include "watchdog.h"
#include "jobs.h"
#include <errno.h>
#include <inttypes.h>

enum { BATCH_MAX=32, BATCH_STEPS=16000000 };
typedef struct { int start,stop,params,count; } ScalarFn;
typedef struct {
    ScalarFn fn[OPS];
    int entry;
    unsigned depth,steps;
    uint64_t start_ms,timeout;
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
