#include "cpu.h"
#include <assert.h>

int main(void){
    assert(cpu_current()->threads==1);
    assert(cpu_plan((CpuTopology){0,0},0).threads==1);
    assert(cpu_plan((CpuTopology){0,0},8).threads==1);
    assert(cpu_plan((CpuTopology){0,12},0).threads==1);
    assert(cpu_plan((CpuTopology){6,12},0).threads==6);
    assert(cpu_plan((CpuTopology){6,12},9).threads==9);
    assert(cpu_plan((CpuTopology){6,12},50).threads==12);
    assert(cpu_plan((CpuTopology){512,1024},0).threads==CPU_THREAD_LIMIT);
    cpu_configure(cpu_plan((CpuTopology){2,2},1));
    assert(cpu_current()->threads==1 && cpu_current()->requested==1);
    return 0;
}
