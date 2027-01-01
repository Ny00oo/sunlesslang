#ifndef SUNLESS_CPU_H
#define SUNLESS_CPU_H
#include <stdbool.h>

enum { CPU_THREAD_LIMIT=256 };
typedef struct {
    unsigned physical,logical; /* Available to the process. Zero means unknown. */
} CpuTopology;
typedef struct {
    CpuTopology available;
    unsigned requested,threads; /* requested == 0 selects automatic mode */
} CpuPlan;

CpuTopology cpu_detect(void);
CpuPlan cpu_plan(CpuTopology available,unsigned requested);
bool cpu_parse(const char *text,unsigned *requested);
/* Set on the main thread before execution. Immutable during a run. */
void cpu_configure(CpuPlan plan);
const CpuPlan *cpu_current(void);
#endif
