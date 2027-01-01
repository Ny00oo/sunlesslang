#include "jobs.h"
#include "thread_pool.h"
#include "cpu.h"
#include <stdlib.h>

#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
typedef struct { SRWLOCK lock; CONDITION_VARIABLE ready; } Gate;
static bool init(Gate *g){
    InitializeSRWLock(&g->lock);
    InitializeConditionVariable(&g->ready);
    return true;
}
static void enter(Gate *g){AcquireSRWLockExclusive(&g->lock);}
static void leave(Gate *g){ReleaseSRWLockExclusive(&g->lock);}
static void sleep_until_ready(Gate *g){
    if(!SleepConditionVariableSRW(&g->ready,&g->lock,INFINITE,0)) abort();
}
static void notify(Gate *g){WakeAllConditionVariable(&g->ready);}
static void dispose(Gate *g){(void)g;}
#elif defined(__linux__) && !defined(_WIN32)
#include <pthread.h>
typedef struct { pthread_mutex_t lock; pthread_cond_t ready; } Gate;
static bool init(Gate *g){
    if(pthread_mutex_init(&g->lock,NULL)) return false;
    if(!pthread_cond_init(&g->ready,NULL)) return true;
    pthread_mutex_destroy(&g->lock);
    return false;
}
static void enter(Gate *g){if(pthread_mutex_lock(&g->lock)) abort();}
static void leave(Gate *g){if(pthread_mutex_unlock(&g->lock)) abort();}
static void sleep_until_ready(Gate *g){if(pthread_cond_wait(&g->ready,&g->lock)) abort();}
static void notify(Gate *g){if(pthread_cond_broadcast(&g->ready)) abort();}
static void dispose(Gate *g){
    pthread_cond_destroy(&g->ready);
    pthread_mutex_destroy(&g->lock);
}
#else
/* The matching pool backend only calls lane zero. */
typedef unsigned Gate;
static bool init(Gate *g){(void)g;return true;}
static void enter(Gate *g){(void)g;}
static void leave(Gate *g){(void)g;}
static void sleep_until_ready(Gate *g){(void)g;abort();}
static void notify(Gate *g){(void)g;}
static void dispose(Gate *g){(void)g;}
#endif

typedef struct {
    unsigned pending[JOB_LIMIT],offset[JOB_LIMIT+1],children[JOB_EDGE_LIMIT];
    unsigned next[JOB_LIMIT],head[3],tail[3];
    Gate gate;
    const Job *jobs;
    void *context;
    unsigned remaining,width,active;
} Batch;

/* Build compact reverse edges in input order. Validate the entire DAG
   before any callback can produce side effects. */
static JobResult prepare(Batch *b,unsigned n){
    unsigned seen[JOB_LIMIT]={0},cursor[JOB_LIMIT],queue[JOB_LIMIT];
    unsigned edges=0,end=0;
    for(unsigned i=0;i<n;i++){
        const Job *j=&b->jobs[i];
        if(!j->run||(unsigned)j->priority>JOB_HIGH||j->requires_count>=n||
           j->requires_count>JOB_EDGE_LIMIT-edges||
           (j->requires_count&&!j->requires_ids)) return JOB_INVALID;
        edges+=j->requires_count;
        for(unsigned k=0;k<j->requires_count;k++){
            unsigned parent=j->requires_ids[k];
            if(parent>=n||parent==i||seen[parent]==i+1) return JOB_INVALID;
            seen[parent]=i+1;
            b->offset[parent+1]++;
        }
        b->pending[i]=j->requires_count;
        if(!j->requires_count) queue[end++]=i;
    }
    for(unsigned i=0;i<n;i++){
        cursor[i]=b->offset[i];
        b->offset[i+1]+=cursor[i];
    }
    for(unsigned i=0;i<n;i++){
        const Job *j=&b->jobs[i];
        for(unsigned k=0;k<j->requires_count;k++)
            b->children[cursor[j->requires_ids[k]]++]=i;
    }
    for(unsigned k=0;k<end;k++){
        unsigned id=queue[k];
        for(unsigned e=b->offset[id];e<b->offset[id+1];e++){
            unsigned child=b->children[e];
            if(!--b->pending[child]) queue[end++]=child;
        }
    }
    return end==n?JOB_OK:JOB_CYCLE;
}

/* Zero terminates each FIFO, so links encode id+1. */
static void enqueue(Batch *b,unsigned id){
    unsigned p=b->jobs[id].priority;
    if(b->tail[p]) b->next[b->tail[p]-1]=id+1;
    else b->head[p]=id+1;
    b->tail[p]=id+1;
}

static unsigned take(Batch *b){
    for(int p=JOB_HIGH;p>=JOB_LOW;p--){
        if(!b->head[p]) continue;
        unsigned id=b->head[p]-1;
        b->head[p]=b->next[id];
        if(!b->head[p]) b->tail[p]=0;
        return id;
    }
    return JOB_LIMIT;
}

static void drain(void *context,unsigned lane,unsigned count){
    Batch *b=context;
    bool used=false;
    enter(&b->gate);
    if(!lane) b->width=count;
    while(b->remaining){
        unsigned id=take(b);
        if(id==JOB_LIMIT){
            sleep_until_ready(&b->gate);
            continue;
        }
        if(!used){used=true;b->active++;}
        leave(&b->gate);
        b->jobs[id].run(b->context,id,lane);
        /* Publishing a completion under the same lock as take() makes
           prerequisite writes visible before a dependent job runs. */
        enter(&b->gate);
        bool ready=false;
        for(unsigned e=b->offset[id];e<b->offset[id+1];e++){
            unsigned child=b->children[e];
            if(!--b->pending[child]){enqueue(b,child);ready=true;}
        }
        if(!--b->remaining||ready) notify(&b->gate);
    }
    leave(&b->gate);
}

JobResult jobs_run(const Job *jobs,unsigned count,void *context,JobStats *stats){
    if(stats) *stats=(JobStats){0};
    if(!count) return JOB_OK;
    if(!jobs||count>JOB_LIMIT) return JOB_INVALID;
    Batch *b=calloc(1,sizeof *b);
    if(!b) return JOB_NO_MEMORY;
    b->jobs=jobs;
    b->context=context;
    b->remaining=count;
    JobResult result=prepare(b,count);
    if(result==JOB_OK){
        for(unsigned i=0;i<count;i++){
            b->pending[i]=jobs[i].requires_count;
            if(!b->pending[i]) enqueue(b,i);
        }
        if(!init(&b->gate)) result=JOB_NO_MEMORY;
        else{
            if(!engine_round(drain,b)) result=JOB_BUSY;
            else if(stats) *stats=(JobStats){b->width,b->active,count,b->offset[count]};
            dispose(&b->gate);
        }
    }
    free(b);
    return result;
}
