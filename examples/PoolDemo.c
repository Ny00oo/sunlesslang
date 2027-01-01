/* Native M19.2 example. The guest job API comes later. */
#include "cpu.h"
#include "thread_pool.h"
#include <stdio.h>

typedef struct {
    unsigned lane_sum[CPU_THREAD_LIMIT];
    unsigned count;
} Sums;

static void sum_lane(void *data,unsigned lane,unsigned count){
    Sums *s=data;
    unsigned sum=0;
    for(unsigned n=lane+1;n<=1000;n+=count) sum+=n;
    s->lane_sum[lane]=sum;
    if(!lane) s->count=count;
}

int main(void){
    cpu_configure(cpu_plan(cpu_detect(),4));
    Sums s={0};
    for(unsigned pass=0;pass<3;pass++){
        if(!engine_round(sum_lane,&s)){engine_pool_close();return 1;}
        unsigned total=0;
        for(unsigned i=0;i<s.count;i++) total+=s.lane_sum[i];
        printf("round=%u workers=%u sum=%u\n",pass+1,s.count-1,total);
        if(total!=500500){engine_pool_close();return 1;}
    }
    engine_pool_close();
    return 0;
}
