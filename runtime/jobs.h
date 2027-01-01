#ifndef SUNLESS_JOBS_H
#define SUNLESS_JOBS_H

enum { JOB_LIMIT=1024, JOB_EDGE_LIMIT=8192 };
typedef enum { JOB_LOW, JOB_NORMAL, JOB_HIGH } JobPriority;
typedef enum { JOB_OK, JOB_INVALID, JOB_CYCLE, JOB_NO_MEMORY, JOB_BUSY } JobResult;
typedef void (*JobFn)(void *context,unsigned id,unsigned lane);
typedef struct {
    JobFn run;
    JobPriority priority;
    const unsigned *requires_ids;
    unsigned requires_count;
} Job;
typedef struct {
    unsigned width,active_lanes,completed,edges;
} JobStats;

/* Main-thread only, synchronous. IDs are array indices. Inputs stay immutable
   until return. Callbacks own their output, may read completed prerequisites,
   must return and must not wait on other jobs or access guest state. */
JobResult jobs_run(const Job *jobs,unsigned count,void *context,JobStats *stats);
#endif
