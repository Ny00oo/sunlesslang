#include "sync.h"
#include "sync_internal.h"
#include "cpu.h"
#include <limits.h>
#include <string.h>

struct SyncMutex {
    Lock native;
    unsigned rank;
    SyncMutex *previous;
};
static _Thread_local SyncMutex *held;
static _Thread_local bool in_job;
static _Thread_local unsigned round_width;
void sync_round_scope(unsigned width){round_width=width;}

bool sync_can_submit(void){return !held&&!in_job;}
void sync_job_scope(bool active){in_job=active;}

SyncMutex *sync_mutex_new(unsigned rank){
    if(!rank) return NULL;
    SyncMutex *m=calloc(1,sizeof *m);
    if(!m) return NULL;
    if(!lock_init(&m->native)){free(m);return NULL;}
    m->rank=rank;
    return m;
}

bool sync_lock(SyncMutex *m){
    if(!m||(held&&held->rank>=m->rank)) return false;
    lock(&m->native);
    m->previous=held;
    held=m;
    return true;
}

bool sync_unlock(SyncMutex *m){
    if(!m||held!=m) return false;
    held=m->previous;
    m->previous=NULL;
    unlock(&m->native);
    return true;
}

void sync_mutex_free(SyncMutex *m){
    if(m){lock_free(&m->native);free(m);}
}

unsigned sync_load(const SyncAtomic *a){return atomic_load(a);}
void sync_store(SyncAtomic *a,unsigned value){atomic_store(a,value);}
unsigned sync_add(SyncAtomic *a,unsigned amount){return atomic_fetch_add(a,amount);}
bool sync_cas(SyncAtomic *a,unsigned *expected,unsigned desired){
    return atomic_compare_exchange_strong(a,expected,desired);
}

struct SyncSemaphore {
    Gate gate;
    unsigned permits,limit;
    bool closed;
};

SyncSemaphore *sync_sem_new(unsigned initial,unsigned limit){
    if(!limit||initial>limit) return NULL;
    SyncSemaphore *s=calloc(1,sizeof *s);
    if(!s||!gate_init(&s->gate)){free(s);return NULL;}
    s->permits=initial;
    s->limit=limit;
    return s;
}

bool sync_sem_take(SyncSemaphore *s,bool block){
    if(!s||(block&&!sync_can_submit())) return false;
    enter(&s->gate);
    while(block&&round_width!=1&&!s->closed&&!s->permits) sleep_until_ready(&s->gate);
    bool ok=!s->closed&&s->permits;
    if(ok) s->permits--;
    leave(&s->gate);
    return ok;
}

bool sync_sem_post(SyncSemaphore *s){
    if(!s) return false;
    enter(&s->gate);
    bool ok=!s->closed&&s->permits<s->limit;
    if(ok){
        s->permits++;
        notify(&s->gate);
    }
    leave(&s->gate);
    return ok;
}

void sync_sem_close(SyncSemaphore *s){
    if(!s) return;
    enter(&s->gate);
    s->closed=true;
    notify(&s->gate);
    leave(&s->gate);
}

void sync_sem_free(SyncSemaphore *s){
    if(s){gate_free(&s->gate);free(s);}
}

struct SyncBarrier {
    Gate gate;
    unsigned participants,waiting,generation;
    bool broken;
};

SyncBarrier *sync_barrier_new(unsigned participants){
    if(!participants||participants>CPU_THREAD_LIMIT) return NULL;
    SyncBarrier *b=calloc(1,sizeof *b);
    if(!b||!gate_init(&b->gate)){free(b);return NULL;}
    b->participants=participants;
    return b;
}

bool sync_arrive(SyncBarrier *b){
    if(!b||!sync_can_submit()||(round_width&&b->participants>round_width)) return false;
    enter(&b->gate);
    unsigned phase=b->generation;
    if(!b->broken){
        if(++b->waiting==b->participants){
            b->waiting=0;
            b->generation++;
            notify(&b->gate);
        }else{
            while(!b->broken&&phase==b->generation) sleep_until_ready(&b->gate);
        }
    }
    /* A later abort cannot revoke a generation already completed. */
    bool ok=phase!=b->generation;
    leave(&b->gate);
    return ok;
}

void sync_barrier_abort(SyncBarrier *b){
    if(!b) return;
    enter(&b->gate);
    b->broken=true;
    notify(&b->gate);
    leave(&b->gate);
}

void sync_barrier_free(SyncBarrier *b){
    if(b){gate_free(&b->gate);free(b);}
}

struct SyncBuffer {
    SyncAtomic refs;
    size_t size;
    unsigned char data[];
};
enum { SNAPSHOT_LIMIT=16*1024*1024 };
static atomic_size_t reserved;

size_t sync_bytes(void){return atomic_load(&reserved);}
SyncBuffer *sync_buffer_copy(const void *src,size_t bytes){
    if(!src||!bytes||bytes>SNAPSHOT_LIMIT-sizeof(SyncBuffer)) return NULL;
    size_t cost=sizeof(SyncBuffer)+bytes,old=sync_bytes();
    do{
        if(old>SNAPSHOT_LIMIT-cost) return NULL;
    }while(!atomic_compare_exchange_weak(&reserved,&old,old+cost));
    SyncBuffer *b=malloc(cost);
    if(!b){atomic_fetch_sub(&reserved,cost);return NULL;}
    atomic_init(&b->refs,1);
    b->size=bytes;
    memcpy(b->data,src,bytes);
    return b;
}

bool sync_retain(SyncBuffer *b){
    if(!b) return false;
    unsigned refs=sync_load(&b->refs);
    do{
        if(!refs||refs==UINT_MAX) return false;
    }while(!sync_cas(&b->refs,&refs,refs+1));
    return true;
}

void sync_release(SyncBuffer *b){
    if(b&&atomic_fetch_sub(&b->refs,1)==1){
        size_t cost=sizeof *b+b->size;
        free(b);
        atomic_fetch_sub(&reserved,cost);
    }
}
const void *sync_data(const SyncBuffer *b){return b?b->data:NULL;}
size_t sync_size(const SyncBuffer *b){return b?b->size:0;}
