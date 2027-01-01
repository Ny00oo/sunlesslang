#ifndef SUNLESS_PROFILER_H
#define SUNLESS_PROFILER_H
#include <stdbool.h>
#include <stdint.h>

typedef enum { PF_JOB, PF_LOAD, PF_PATH, PF_RENDER, PF_PHYSICS, PF_MOTION, PF_KINDS } PfKind;
typedef enum { PF_IDLE, PF_JOIN, PF_AWAIT, PF_BACKGROUND, PF_GATE, PF_WAITS } PfWait;
typedef enum { PF_HIT, PF_MISS, PF_REUSE, PF_EVICT, PF_REQUEST, PF_PUBLISH,
               PF_DROP, PF_BYTES, PF_DRAW, PF_FRAME, PF_COUNTERS } PfCounter;

// Written only before pool creation and after all workers have joined.
extern bool pf_enabled;
void pf_begin(bool enabled);
void pf_lane_begin(unsigned lane);
void pf_lane_end(void);
uint64_t pf_clock(void);
static inline uint64_t pf_now(void){return pf_enabled?pf_clock():0;}
void pf_task(PfKind kind,uint64_t queued,uint64_t start);
void pf_wait(PfWait kind,uint64_t start);
void pf_add(PfCounter counter,uint64_t amount);
void pf_memory(unsigned used,unsigned cached);
void pf_render(bool frame,uint64_t start);
void pf_report(void);
#endif
