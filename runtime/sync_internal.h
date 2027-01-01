#ifndef SUNLESS_SYNC_INTERNAL_H
#define SUNLESS_SYNC_INTERNAL_H
#include <stdbool.h>
#include <stdlib.h>
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef SRWLOCK Lock;
typedef CONDITION_VARIABLE Condition;

static inline void lock(Lock *m){AcquireSRWLockExclusive(m);}
static inline void unlock(Lock *m){ReleaseSRWLockExclusive(m);}
static inline void wait_for(Condition *c,Lock *m){
    if(!SleepConditionVariableSRW(c,m,INFINITE,0)) abort();
}
static inline void wake_all(Condition *c){WakeAllConditionVariable(c);}

static inline bool lock_init(Lock *m){InitializeSRWLock(m);return true;}
static inline bool cond_init(Condition *c){InitializeConditionVariable(c);return true;}
static inline void lock_free(Lock *m){(void)m;}
static inline void cond_free(Condition *c){(void)c;}
#elif defined(__linux__) && !defined(_WIN32)
#include <pthread.h>

typedef pthread_mutex_t Lock;
typedef pthread_cond_t Condition;

static inline void lock(Lock *m){if(pthread_mutex_lock(m)) abort();}
static inline void unlock(Lock *m){if(pthread_mutex_unlock(m)) abort();}
static inline void wait_for(Condition *c,Lock *m){if(pthread_cond_wait(c,m)) abort();}
static inline void wake_all(Condition *c){if(pthread_cond_broadcast(c)) abort();}

static inline bool lock_init(Lock *m){return !pthread_mutex_init(m,NULL);}
static inline bool cond_init(Condition *c){return !pthread_cond_init(c,NULL);}
static inline void lock_free(Lock *m){if(pthread_mutex_destroy(m)) abort();}
static inline void cond_free(Condition *c){if(pthread_cond_destroy(c)) abort();}
#else
typedef unsigned Lock;
typedef unsigned Condition;
static inline bool lock_init(Lock *m){(void)m;return true;}
static inline bool cond_init(Condition *c){(void)c;return true;}
static inline void lock_free(Lock *m){(void)m;}
static inline void cond_free(Condition *c){(void)c;}
static inline void lock(Lock *m){(void)m;}
static inline void unlock(Lock *m){(void)m;}
static inline void wait_for(Condition *c,Lock *m){(void)c;(void)m;abort();}
static inline void wake_all(Condition *c){(void)c;}
#endif

typedef struct { Lock mutex; Condition ready; } Gate;
static inline bool gate_init(Gate *g){
    if(!lock_init(&g->mutex)) return false;
    if(cond_init(&g->ready)) return true;
    lock_free(&g->mutex);
    return false;
}
static inline void gate_free(Gate *g){
    cond_free(&g->ready);
    lock_free(&g->mutex);
}
static inline void enter(Gate *g){lock(&g->mutex);}
static inline void leave(Gate *g){unlock(&g->mutex);}
static inline void sleep_until_ready(Gate *g){wait_for(&g->ready,&g->mutex);}
static inline void notify(Gate *g){wake_all(&g->ready);}

/* Per-thread restrictions shared by the pool, scheduler and sync API. */
bool sync_can_submit(void);
void sync_round_scope(unsigned width);
void sync_job_scope(bool active);
#endif
