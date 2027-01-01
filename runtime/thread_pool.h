#ifndef SUNLESS_THREAD_POOL_H
#define SUNLESS_THREAD_POOL_H

#include <stdbool.h>

/* One owner per engine. Start, submit and stop on that same thread.
   A round calls fn once per lane (owner = 0), then joins the round.
   Callbacks must return, use disjoint output and never access VM state.
   They cannot submit or stop recursively. Context lives until return. */
typedef struct ThreadPool ThreadPool;
typedef void (*PoolWork)(void *context,unsigned lane,unsigned count);

/* NULL is a valid, allocation-free serial executor, including on failure. */
ThreadPool *pool_start(unsigned threads);
unsigned pool_width(const ThreadPool *pool);
/* Split phase: workers only. Owner must join before reuse or teardown. */
bool pool_begin(ThreadPool *pool,PoolWork fn,void *context);
bool pool_join(ThreadPool *pool);
bool pool_round(ThreadPool *pool,PoolWork fn,void *context);
bool pool_stop(ThreadPool **pool);

/* Engine-owned lazy instance, main thread only. */
bool engine_round(PoolWork fn,void *context);
void engine_pool_close(void);
#endif
