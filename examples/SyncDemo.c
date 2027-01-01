/* Sum a shared immutable byte buffer with a bounded reader count. */
#include "cpu.h"
#include "sync.h"
#include "thread_pool.h"
#include <stdio.h>

typedef struct {
    SyncBuffer *bytes;
    SyncMutex *mutex;
    SyncSemaphore *slots;
    SyncBarrier *done;
    SyncAtomic finished;
    unsigned sum;
} Demo;

static void sum_part(void *context,unsigned lane,unsigned count){
    Demo *d=context;
    if(!sync_sem_take(d->slots,true)){
        sync_barrier_abort(d->done);
        return;
    }
    const unsigned char *data=sync_data(d->bytes);
    unsigned total=0;
    for(size_t i=lane;i<sync_size(d->bytes);i+=count) total+=data[i];
    sync_sem_post(d->slots);
    if(!sync_lock(d->mutex)){
        sync_barrier_abort(d->done);
        return;
    }
    d->sum+=total;
    sync_unlock(d->mutex);
    if(sync_arrive(d->done)&&d->sum==32640) sync_add(&d->finished,1);
}

int main(void){
    unsigned char data[256];
    for(unsigned i=0;i<256;i++) data[i]=(unsigned char)i;
    ThreadPool *pool=pool_start(cpu_plan(cpu_detect(),4).threads);
    unsigned n=pool_width(pool);
    Demo d={0};
    d.bytes=sync_buffer_copy(data,sizeof data);
    d.mutex=sync_mutex_new(1);
    d.slots=sync_sem_new(2,2);
    d.done=sync_barrier_new(n);
    bool ok=d.bytes&&d.mutex&&d.slots&&d.done&&pool_round(pool,sum_part,&d);
    pool_stop(&pool);
    sync_barrier_free(d.done);
    sync_sem_free(d.slots);
    sync_mutex_free(d.mutex);
    sync_release(d.bytes);
    printf("threads=%u finished=%u sum=%u reserved=%zu\n",
           n,sync_load(&d.finished),d.sum,sync_bytes());
    return ok&&sync_load(&d.finished)==n&&!sync_bytes()?0:1;
}
