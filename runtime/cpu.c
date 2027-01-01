#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "cpu.h"
#include <string.h>
#include <stdlib.h>

static CpuPlan current={{0,0},0,1};
void cpu_configure(CpuPlan plan){current=plan;}
const CpuPlan *cpu_current(void){return &current;}

bool cpu_parse(const char *text,unsigned *requested){
    if(!strcmp(text,"auto")){*requested=0;return true;}
    if(*text<'1'||*text>'9') return false;
    unsigned n=0;
    for(;*text;text++){
        if(*text<'0'||*text>'9') return false;
        n=n*10+(unsigned)(*text-'0');
        if(n>CPU_THREAD_LIMIT) return false;
    }
    *requested=n;
    return true;
}

CpuPlan cpu_plan(CpuTopology available,unsigned requested){
    unsigned n=requested?requested:available.physical;
    if(n>available.logical) n=available.logical;
    if(n>CPU_THREAD_LIMIT) n=CPU_THREAD_LIMIT;
    return (CpuPlan){available,requested,n?n:1};
}

#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
#include <windows.h>
CpuTopology cpu_detect(void){
    /* Both APIs describe the calling group. Do not mix masks across groups. */
    DWORD_PTR allowed,system;
    CpuTopology result={0,0};
    if(!GetProcessAffinityMask(GetCurrentProcess(),&allowed,&system)) return result;
    allowed &= system;
    for(DWORD_PTR bits=allowed;bits;bits&=bits-1) result.logical++;
    DWORD size=0;
    GetLogicalProcessorInformation(NULL,&size);
    if(!size) return result;
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION *info=malloc(size);
    if(!info) return result;
    if(GetLogicalProcessorInformation(info,&size)){
        DWORD_PTR covered=0;
        for(size_t i=0;i<size/sizeof(*info);i++){
            if(info[i].Relationship!=RelationProcessorCore) continue;
            DWORD_PTR mask=info[i].ProcessorMask&allowed;
            if(mask){result.physical++;covered|=mask;}
        }
        if(covered!=allowed) result.physical=0;
    }
    free(info);
    return result;
}
#elif defined(__linux__) && !defined(_WIN32)
#include <sched.h>
#include <stdio.h>
/* Siblings have the same first CPU even when that CPU is outside affinity. */
static bool core_id(unsigned cpu,unsigned *id){
    char path[128];
    snprintf(path,sizeof path,"/sys/devices/system/cpu/cpu%u/topology/thread_siblings_list",cpu);
    FILE *f=fopen(path,"r");
    if(!f) return false;
    int count=fscanf(f,"%u",id);
    fclose(f);
    return count==1;
}
CpuTopology cpu_detect(void){
    CpuTopology result={0,0};
    cpu_set_t allowed;
    if(sched_getaffinity(0,sizeof allowed,&allowed)) return result;
    unsigned cores[CPU_SETSIZE];
    bool complete=true;
    for(unsigned i=0;i<CPU_SETSIZE;i++){
        if(!CPU_ISSET(i,&allowed)) continue;
        result.logical++;
        unsigned id;
        if(!complete||!core_id(i,&id)){complete=false;continue;}
        unsigned j=0;
        while(j<result.physical&&cores[j]!=id) j++;
        if(j==result.physical) cores[result.physical++]=id;
    }
    if(!complete) result.physical=0;
    return result;
}
#else
CpuTopology cpu_detect(void){return (CpuTopology){0,0};}
#endif
