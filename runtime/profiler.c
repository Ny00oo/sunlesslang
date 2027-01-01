#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#include <time.h>
#else
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "profiler.h"
#include "cpu.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

// One writer per lane. No allocation, locks, guest names or unbounded traces.
typedef struct { uint64_t count,run,queue,longest,max_queue; } Task;
typedef struct {
    bool used,cpu_ok;
    uint64_t start,cpu_start,wall,cpu,wait[PF_WAITS];
    Task tasks[PF_KINDS];
} Lane;
static struct {
    Lane lanes[CPU_THREAD_LIMIT];
    uint64_t counts[PF_COUNTERS],draw_ns,frame_ns,max_frame,used,cached;
} data;
static _Thread_local Lane *local;
bool pf_enabled;
#ifdef _WIN32
static uint64_t frequency;
#endif

uint64_t pf_clock(void){
#ifdef _WIN32
    LARGE_INTEGER t;
    if(!frequency||!QueryPerformanceCounter(&t)) return 0;
    uint64_t n=(uint64_t)t.QuadPart;
    return n/frequency*1000000000+(n%frequency)*1000000000/frequency;
#else
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)) return 0;
    return (uint64_t)t.tv_sec*1000000000+t.tv_nsec;
#endif
}

static bool cpu_time(uint64_t *ns){
#ifdef _WIN32
    FILETIME a,b,k,u;
    if(!GetThreadTimes(GetCurrentThread(),&a,&b,&k,&u)) return false;
    *ns=(((uint64_t)k.dwHighDateTime<<32)+k.dwLowDateTime+
         ((uint64_t)u.dwHighDateTime<<32)+u.dwLowDateTime)*100;
#else
    struct timespec t;
    if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)) return false;
    *ns=(uint64_t)t.tv_sec*1000000000+t.tv_nsec;
#endif
    return true;
}
static uint64_t delta(uint64_t end,uint64_t start){return start&&end>start?end-start:0;}
static void maximum(uint64_t *v,uint64_t n){if(n>*v) *v=n;}

void pf_lane_begin(unsigned lane){
    if(!pf_enabled) return;
    local=&data.lanes[lane];
    local->used=true;
    local->start=pf_clock();
    local->cpu_ok=cpu_time(&local->cpu_start);
}
void pf_lane_end(void){
    if(!pf_enabled) return;
    uint64_t end;
    local->cpu_ok=local->cpu_ok&&cpu_time(&end)&&end>=local->cpu_start;
    if(local->cpu_ok) local->cpu=end-local->cpu_start;
    local->wall=delta(pf_clock(),local->start);
    local=NULL;
}
void pf_begin(bool enabled){
    pf_enabled=enabled;
    if(!enabled) return;
    memset(&data,0,sizeof data);
#ifdef _WIN32
    LARGE_INTEGER f;
    frequency=QueryPerformanceFrequency(&f)?(uint64_t)f.QuadPart:0;
#endif
    pf_lane_begin(0);
}
void pf_task(PfKind kind,uint64_t queued,uint64_t start){
    Task *t=&local->tasks[kind];
    uint64_t run=delta(pf_clock(),start),queue=delta(start,queued);
    t->count++;
    t->run+=run;
    t->queue+=queue;
    maximum(&t->longest,run);
    maximum(&t->max_queue,queue);
}
void pf_wait(PfWait kind,uint64_t start){
    local->wait[kind]+=delta(pf_clock(),start);
}
// Resource and graphics APIs are owner-only.
void pf_add(PfCounter key,uint64_t n){if(pf_enabled) data.counts[key]+=n;}
void pf_memory(unsigned used,unsigned cached){
    if(!pf_enabled) return;
    maximum(&data.used,used);
    maximum(&data.cached,cached);
}
void pf_render(bool frame,uint64_t start){
    if(!pf_enabled) return;
    uint64_t ns=delta(pf_clock(),start);
    if(frame){
        data.counts[PF_FRAME]++;
        data.frame_ns+=ns;
        maximum(&data.max_frame,ns);
    }else{
        data.counts[PF_DRAW]++;
        data.draw_ns+=ns;
    }
}

void pf_report(void){
    static const char *names[]={"job","load","navigation","render","physics","motion"};
    static const char *waits[]={"idle","wave_join","job_await","background","gate"};
    static const char *keys[]={"hits","misses","idle_hits","evictions","async_requests",
        "published","discarded","published_bytes","draw_calls","frame_calls"};
    fprintf(stderr,",\"engine\":{\"thread_budget\":%u,\"threads\":[",cpu_current()->threads);
    for(unsigned i=0;i<CPU_THREAD_LIMIT;i++){
        Lane *l=&data.lanes[i];
        if(!l->used) continue;
        fprintf(stderr,"%s{\"lane\":%u,\"wall_ns\":%" PRIu64 ",\"cpu_ns\":",i?",":"",i,l->wall);
        if(l->cpu_ok) fprintf(stderr,"%" PRIu64,l->cpu);
        else fputs("null",stderr);
        fputs(",\"cpu_permille\":",stderr);
        if(l->cpu_ok&&l->wall){
            double ratio=1000.0*(double)l->cpu/(double)l->wall;
            fprintf(stderr,"%u",ratio>=1000?1000:(unsigned)(ratio+0.5));
        }else fputs("null",stderr);
        fputs(",\"wait_ns\":{",stderr);
        for(int k=0;k<PF_WAITS;k++) fprintf(stderr,"%s\"%s\":%" PRIu64,k?",":"",waits[k],l->wait[k]);
        fputs("},\"tasks\":{",stderr);
        for(int k=0;k<PF_KINDS;k++){
            Task *t=l->tasks+k;
            fprintf(stderr,"%s\"%s\":{\"count\":%" PRIu64 ",\"run_ns\":%" PRIu64
                    ",\"queue_ns\":%" PRIu64 ",\"max_run_ns\":%" PRIu64
                    ",\"max_queue_ns\":%" PRIu64 "}",k?",":"",names[k],
                    t->count,t->run,t->queue,t->longest,t->max_queue);
        }
        fputs("}}",stderr);
    }
    fprintf(stderr,"],\"resources\":{\"peak_bytes\":%" PRIu64 ",\"peak_cached_bytes\":%" PRIu64,
            data.used,data.cached);
    for(int k=0;k<PF_DRAW;k++) fprintf(stderr,",\"%s\":%" PRIu64,keys[k],data.counts[k]);
    fprintf(stderr,"},\"render\":{\"draw_calls\":%" PRIu64 ",\"draw_ns\":%" PRIu64
            ",\"frame_calls\":%" PRIu64 ",\"frame_ns\":%" PRIu64 ",\"max_frame_ns\":%" PRIu64 "}}",
            data.counts[PF_DRAW],data.draw_ns,data.counts[PF_FRAME],data.frame_ns,data.max_frame);
}
