/* Four terrain chunks -> two region totals -> one world total. */
#include "jobs.h"
#include "cpu.h"
#include "thread_pool.h"
#include <stdio.h>

static void terrain(void *context,unsigned id,unsigned lane){
    unsigned *values=context;
    (void)lane;
    if(id<4){
        unsigned solid=0;
        for(unsigned i=0;i<1000000;i++) solid+=((i+id)%4<=id);
        values[id]=solid;
    }else{
        unsigned left=(id-4)*2;
        values[id]=values[left]+values[left+1];
    }
}

int main(void){
    cpu_configure(cpu_plan(cpu_detect(),4));
    unsigned values[7]={0};
    const unsigned pairs[][2]={{0,1},{2,3},{4,5}};
    Job jobs[]={
        {terrain,JOB_LOW,NULL,0},{terrain,JOB_NORMAL,NULL,0},
        {terrain,JOB_HIGH,NULL,0},{terrain,JOB_NORMAL,NULL,0},
        {terrain,JOB_HIGH,pairs[0],2},{terrain,JOB_HIGH,pairs[1],2},
        {terrain,JOB_HIGH,pairs[2],2}
    };
    JobStats stats;
    JobResult result=jobs_run(jobs,7,values,&stats);
    engine_pool_close();
    if(result!=JOB_OK||values[6]!=2500000) return 1;
    printf("jobs=%u edges=%u active=%u regions=%u,%u solid=%u\n",
           stats.completed,stats.edges,stats.active_lanes,values[4],values[5],values[6]);
    return 0;
}
