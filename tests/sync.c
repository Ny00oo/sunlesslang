#include "sync.h"
#include "thread_pool.h"
#include "cpu.h"
#include "jobs.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static SyncAtomic count,inside;
static SyncMutex *low,*high;
static SyncSemaphore *slots;
static SyncBarrier *barrier;
static SyncBuffer *input;
static unsigned protected_count,values[4];

static void stress(void *ctx,unsigned lane,unsigned n){
    (void)ctx;
    for(unsigned r=1;r<=500;r++){
        assert(sync_retain(input));
        assert(!memcmp(sync_data(input),"shared",7));
        SyncBuffer *local=sync_buffer_copy(sync_data(input),sync_size(input));
        assert(local);
        sync_release(local);
        sync_release(input);
        assert(sync_sem_take(slots,true));
        assert(sync_add(&inside,1)<2);
        assert(sync_lock(low));
        assert(sync_lock(high));
        protected_count++;
        assert(sync_unlock(high));
        assert(sync_unlock(low));
        assert(atomic_fetch_sub(&inside,1)>0);
        assert(sync_sem_post(slots));
        sync_add(&count,1);
        values[lane]=r;
        assert(sync_arrive(barrier));
        for(unsigned j=0;j<n;j++) assert(values[j]==r);
        assert(sync_load(&count)==n*r&&protected_count==n*r);
        assert(sync_arrive(barrier));
    }
}

static void cancel_waits(void *ctx,unsigned lane,unsigned n){
    (void)ctx;
    assert(n==4);
    if(lane==0){
        assert(sync_lock(low));
        while(sync_load(&count)!=3){}
        sync_sem_close(slots);
        sync_barrier_abort(barrier);
        assert(sync_unlock(low));
    }else{
        assert(!sync_unlock(low));
        sync_add(&count,1);
        if(lane==1) assert(!sync_sem_take(slots,true));
        else assert(!sync_arrive(barrier));
    }
}

static void restricted(void *ctx,unsigned id,unsigned lane){
    (void)ctx;(void)id;(void)lane;
    assert(!sync_sem_take(slots,true));
    assert(!sync_arrive(barrier));
    assert(sync_lock(low));
    assert(sync_unlock(low));
}

static void single(void *ctx,unsigned lane,unsigned n){
    (void)ctx;
    assert(!lane&&n==1);
    assert(!sync_sem_take(slots,true));
    assert(!sync_arrive(barrier));
}

int main(void){
    assert(!sync_mutex_new(0)&&!sync_sem_new(2,1)&&!sync_sem_new(0,0));
    assert(!sync_barrier_new(0)&&!sync_barrier_new(CPU_THREAD_LIMIT+1));
    low=sync_mutex_new(1);high=sync_mutex_new(2);
    slots=sync_sem_new(2,2);
    barrier=sync_barrier_new(4);
    assert(low&&high&&slots&&barrier);
    assert(!sync_sem_post(slots));
    assert(sync_lock(low)&&!sync_lock(low)&&sync_lock(high));
    assert(!sync_unlock(low)&&!sync_lock(low));
    assert(!sync_sem_take(slots,true)&&!sync_arrive(barrier));
    assert(!engine_round(stress,NULL));
    assert(sync_unlock(high)&&sync_unlock(low)&&!sync_unlock(low));
    unsigned expected=1;
    assert(!sync_cas(&count,&expected,5)&&expected==0);
    assert(sync_cas(&count,&expected,5)&&sync_load(&count)==5);
    sync_store(&count,0);
    char original[]="shared";
    input=sync_buffer_copy(original,sizeof original);
    original[0]='X';
    assert(input&&sync_size(input)==7&&sync_bytes()>=7);
    assert(!sync_buffer_copy(original,(size_t)-1)&&!sync_buffer_copy(NULL,7));
    ThreadPool *p=pool_start(4);
    assert(p&&pool_round(p,stress,NULL));
    assert(protected_count==2000&&sync_load(&inside)==0);
    sync_release(input);
    assert(!sync_bytes());
    assert(sync_sem_take(slots,false)&&sync_sem_take(slots,false));
    assert(!sync_sem_take(slots,false)&&pool_round(NULL,single,NULL));
    sync_store(&count,0);
    /* Only lane zero owns this mutex. Acquire inside the callback instead
       of holding a lock across submission. */
    assert(pool_round(p,cancel_waits,NULL));
    assert(!sync_sem_post(slots)&&!sync_arrive(barrier));
    assert(pool_stop(&p));
    sync_barrier_free(barrier);
    sync_sem_free(slots);
    barrier=sync_barrier_new(1);slots=sync_sem_new(1,1);
    assert(barrier&&slots&&sync_arrive(barrier));
    Job jobs[64];
    for(unsigned i=0;i<64;i++) jobs[i]=(Job){restricted,JOB_NORMAL,NULL,0};
    cpu_configure(cpu_plan((CpuTopology){4,4},4));
    assert(jobs_run(jobs,64,NULL,NULL)==JOB_OK);
    engine_pool_close();
    sync_barrier_free(barrier);
    sync_sem_free(slots);
    sync_mutex_free(high);
    sync_mutex_free(low);
    puts("Mutex ordering, atomics, semaphore, 1000 barrier phases, shutdown and snapshots OK");
}
