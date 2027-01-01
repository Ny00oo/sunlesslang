#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "thread_pool.h"
#include "cpu.h"
#include <stdlib.h>

#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
typedef HANDLE Thread;
typedef DWORD Owner;
typedef SRWLOCK Lock;
typedef CONDITION_VARIABLE Condition;
static Owner self_id(void){return GetCurrentThreadId();}
static bool owner_is(Owner id){return id==self_id();}
static void lock(Lock *m){AcquireSRWLockExclusive(m);}
static void unlock(Lock *m){ReleaseSRWLockExclusive(m);}
static void wait_for(Condition *c,Lock *m){
    if(!SleepConditionVariableSRW(c,m,INFINITE,0)) abort();
}
static void wake_all(Condition *c){WakeAllConditionVariable(c);}
static void join_thread(Thread t){
    if(WaitForSingleObject(t,INFINITE)!=WAIT_OBJECT_0) abort();
    CloseHandle(t);
}
#define ENTRY unsigned __stdcall
#define FINISH 0
#elif defined(__linux__) && !defined(_WIN32)
#include <pthread.h>
typedef pthread_t Thread;
typedef pthread_t Owner;
typedef pthread_mutex_t Lock;
typedef pthread_cond_t Condition;
static Owner self_id(void){return pthread_self();}
static bool owner_is(Owner id){return pthread_equal(id,self_id())!=0;}
static void lock(Lock *m){if(pthread_mutex_lock(m)) abort();}
static void unlock(Lock *m){if(pthread_mutex_unlock(m)) abort();}
static void wait_for(Condition *c,Lock *m){if(pthread_cond_wait(c,m)) abort();}
static void wake_all(Condition *c){if(pthread_cond_broadcast(c)) abort();}
static void join_thread(Thread t){if(pthread_join(t,NULL)) abort();}
#define ENTRY void *
#define FINISH NULL
#endif

static _Thread_local bool submitting;

#ifdef ENTRY
typedef struct {
    Thread handle;
    ThreadPool *pool;
    unsigned lane;
} Worker;

struct ThreadPool {
    Owner owner;
    unsigned width,started,pending;
    bool stopping,busy,phase;
    Lock mutex;
    Condition ready,done;
    PoolWork fn;
    void *context;
    Worker worker[];
};

static ENTRY worker_main(void *arg){
    Worker *w=arg;
    ThreadPool *p=w->pool;
    bool seen=false;
    lock(&p->mutex);
    for(;;){
        while(!p->stopping && seen==p->phase) wait_for(&p->ready,&p->mutex);
        if(p->stopping) break;
        seen=p->phase;
        PoolWork fn=p->fn;
        void *ctx=p->context;
        unlock(&p->mutex);
        submitting=true;
        fn(ctx,w->lane,p->width);
        submitting=false;
        lock(&p->mutex);
        if(--p->pending==0) wake_all(&p->done);
    }
    unlock(&p->mutex);
    return FINISH;
}

static bool init_sync(ThreadPool *p){
#ifdef _WIN32
    InitializeSRWLock(&p->mutex);
    InitializeConditionVariable(&p->ready);
    InitializeConditionVariable(&p->done);
#else
    if(pthread_mutex_init(&p->mutex,NULL)) return false;
    if(pthread_cond_init(&p->ready,NULL)){
        pthread_mutex_destroy(&p->mutex);
        return false;
    }
    if(pthread_cond_init(&p->done,NULL)){
        pthread_cond_destroy(&p->ready);
        pthread_mutex_destroy(&p->mutex);
        return false;
    }
#endif
    return true;
}

bool pool_stop(ThreadPool **slot){
    if(!slot) return false;
    ThreadPool *p=*slot;
    if(!p) return true;
    if(!owner_is(p->owner)||p->busy) return false;
    lock(&p->mutex);
    p->stopping=true;
    wake_all(&p->ready);
    unlock(&p->mutex);
    for(unsigned i=0;i<p->started;i++) join_thread(p->worker[i].handle);
#ifndef _WIN32
    pthread_cond_destroy(&p->done);
    pthread_cond_destroy(&p->ready);
    pthread_mutex_destroy(&p->mutex);
#endif
    free(p);
    *slot=NULL;
    return true;
}

static bool spawn(Worker *w){
#ifdef SUNLESS_POOL_TEST
    extern unsigned pool_fail_lane;
    if(w->lane==pool_fail_lane) return false;
#endif
#ifdef _WIN32
    w->handle=(HANDLE)_beginthreadex(NULL,0,worker_main,w,0,NULL);
    return w->handle!=NULL;
#else
    return pthread_create(&w->handle,NULL,worker_main,w)==0;
#endif
}

ThreadPool *pool_start(unsigned threads){
    if(threads<2||threads>CPU_THREAD_LIMIT) return NULL;
    ThreadPool *p=calloc(1,sizeof *p+(threads-1)*sizeof(Worker));
    if(!p) return NULL;
    if(!init_sync(p)){free(p);return NULL;}
    p->owner=self_id();
    p->width=threads;
    for(unsigned i=1;i<threads;i++){
        Worker *w=&p->worker[i-1];
        w->pool=p;
        w->lane=i;
        if(!spawn(w)){
            pool_stop(&p);
            return NULL;
        }
        p->started++;
    }
    return p;
}

unsigned pool_width(const ThreadPool *p){return p?p->width:1;}
#else
ThreadPool *pool_start(unsigned threads){(void)threads;return NULL;}
unsigned pool_width(const ThreadPool *p){(void)p;return 1;}
bool pool_stop(ThreadPool **slot){return slot && !*slot;}
#endif


bool pool_round(ThreadPool *p,PoolWork fn,void *ctx){
    if(!fn||submitting) return false;
#ifdef ENTRY
    if(p){
        if(!owner_is(p->owner)||p->busy) return false;
        p->busy=true;
        lock(&p->mutex);
        p->fn=fn;
        p->context=ctx;
        p->pending=p->started;
        /* The phase can only toggle after every worker consumed the last one. */
        p->phase=!p->phase;
        wake_all(&p->ready);
        unlock(&p->mutex);
        submitting=true;
        fn(ctx,0,p->width);
        submitting=false;
        lock(&p->mutex);
        while(p->pending) wait_for(&p->done,&p->mutex);
        p->fn=NULL;
        p->context=NULL;
        unlock(&p->mutex);
        p->busy=false;
        return true;
    }
#else
    (void)p;
#endif
    submitting=true;
    fn(ctx,0,1);
    submitting=false;
    return true;
}

static ThreadPool *engine;
static bool initialized;

bool engine_round(PoolWork fn,void *ctx){
    if(!fn||submitting) return false;
    if(!initialized){
        engine=pool_start(cpu_current()->threads);
        initialized=true;
    }
    return pool_round(engine,fn,ctx);
}

void engine_pool_close(void){
    if(!submitting && pool_stop(&engine)) initialized=false;
}
