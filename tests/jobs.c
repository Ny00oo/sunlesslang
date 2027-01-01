#include "jobs.h"
#include "cpu.h"
#include "thread_pool.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

unsigned pool_fail_lane;
static unsigned order[16],pos;
static void trace(void *ctx,unsigned id,unsigned lane){
    (void)ctx;
    assert(lane==0);
    order[pos++]=id;
}

static void graph_tests(void){
    unsigned first[]={1},both[]={0,2};
    Job j[]={{trace,JOB_HIGH,first,1},{trace,JOB_NORMAL,NULL,0},
             {trace,JOB_NORMAL,NULL,0},{trace,JOB_LOW,NULL,0},
             {trace,JOB_HIGH,both,2}};
    JobStats s;
    assert(jobs_run(j,5,NULL,&s)==JOB_OK);
    unsigned expected[]={1,0,2,4,3};
    assert(pos==5&&!memcmp(order,expected,sizeof order[0]*5));
    assert(s.width==1&&s.edges==3&&s.completed==5&&s.active_lanes==1);
    pos=0;
    j[1].requires_ids=both;j[1].requires_count=1;
    assert(jobs_run(j,5,NULL,&s)==JOB_CYCLE && !pos && !s.completed);
    j[1].requires_count=0;
    both[1]=0;
    assert(jobs_run(j,5,NULL,NULL)==JOB_INVALID);
    both[1]=5;
    assert(jobs_run(j,5,NULL,NULL)==JOB_INVALID);
    both[1]=4;
    assert(jobs_run(j,5,NULL,NULL)==JOB_INVALID);
    both[1]=2;
    j[0].requires_ids=NULL;
    assert(jobs_run(j,5,NULL,NULL)==JOB_INVALID);
    j[0].requires_count=0;j[0].priority=(JobPriority)3;
    assert(jobs_run(j,5,NULL,NULL)==JOB_INVALID);
    j[0].priority=JOB_NORMAL;j[0].run=NULL;
    assert(jobs_run(j,5,NULL,NULL)==JOB_INVALID&&!pos);
    assert(jobs_run(NULL,0,NULL,&s)==JOB_OK&&!s.completed);
    assert(jobs_run(NULL,1,NULL,NULL)==JOB_INVALID);
    assert(jobs_run(j,JOB_LIMIT+1,NULL,NULL)==JOB_INVALID);
}

static unsigned results[JOB_LIMIT];
static Job tasks[JOB_LIMIT];
static unsigned parents[JOB_LIMIT][10];
static void compute(void *ctx,unsigned id,unsigned lane){
    (void)ctx;(void)lane;
    assert(!results[id]);
    for(unsigned i=0;i<tasks[id].requires_count;i++){
        unsigned parent=parents[id][i];
        assert(results[parent]==parent+1);
    }
    results[id]=id+1;
    if(!id) assert(jobs_run(tasks,1,NULL,NULL)==JOB_BUSY);
}

/* Hold the first lane until the other has drained all independent work.
   A static split or callbacks under the queue lock would time out. */
static atomic_uint progress;
static void skew(void *ctx,unsigned id,unsigned lane){
    (void)ctx;
    results[id]=lane;
    if(!id){
        while(atomic_load(&progress)<63){}
    }else atomic_fetch_add(&progress,1);
}

int main(void){
    cpu_configure(cpu_plan((CpuTopology){4,4},1));
    graph_tests();
    engine_pool_close();
    cpu_configure(cpu_plan((CpuTopology){4,4},2));
    JobStats s;
    for(unsigned i=0;i<64;i++) tasks[i]=(Job){skew,JOB_NORMAL,NULL,0};
    assert(jobs_run(tasks,64,NULL,&s)==JOB_OK&&s.active_lanes==2);
    for(unsigned i=1;i<64;i++) assert(results[i]!=results[0]);
    engine_pool_close();
    cpu_configure(cpu_plan((CpuTopology){4,4},4));
    unsigned edges=0;
    for(unsigned i=0;i<JOB_LIMIT;i++){
        /* Eight roots, then 64 extra edges across successive levels. */
        unsigned n=i<8?0:(i>=16&&i<80?9:8);
        for(unsigned k=0;k<n;k++) parents[i][k]=(i/8)*8-k-1;
        tasks[i]=(Job){compute,(JobPriority)(i%3),parents[i],n};
        edges+=n;
    }
    assert(edges==JOB_EDGE_LIMIT);
    for(unsigned pass=0;pass<20;pass++){
        memset(results,0,sizeof results);
        assert(jobs_run(tasks,JOB_LIMIT,NULL,&s)==JOB_OK);
        assert(s.completed==JOB_LIMIT&&s.edges==JOB_EDGE_LIMIT);
        for(unsigned i=0;i<JOB_LIMIT;i++) assert(results[i]==i+1);
    }
    tasks[100].requires_count=9;
    parents[100][8]=91;
    assert(jobs_run(tasks,JOB_LIMIT,NULL,NULL)==JOB_INVALID);
    engine_pool_close();
    pool_fail_lane=2;
    graph_tests();
    engine_pool_close();
    puts("Priority, FIFO, dependency publication, skew, limits and rollback OK");
}
