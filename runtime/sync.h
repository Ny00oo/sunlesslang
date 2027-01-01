#ifndef SUNLESS_SYNC_H
#define SUNLESS_SYNC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdatomic.h>

typedef struct SyncMutex SyncMutex;
typedef struct SyncSemaphore SyncSemaphore;
typedef struct SyncBarrier SyncBarrier;
typedef struct SyncBuffer SyncBuffer;

/* Acquire strictly increasing nonzero ranks. Release in reverse order.
   Destroy all synchronization objects only after their users have joined. */
SyncMutex *sync_mutex_new(unsigned rank);
bool sync_lock(SyncMutex *m);
bool sync_unlock(SyncMutex *m);
void sync_mutex_free(SyncMutex *m);

/* Sequentially consistent. Add returns the previous value. */
typedef atomic_uint SyncAtomic;
unsigned sync_load(const SyncAtomic *a);
void sync_store(SyncAtomic *a,unsigned value);
unsigned sync_add(SyncAtomic *a,unsigned amount);
bool sync_cas(SyncAtomic *a,unsigned *expected,unsigned desired);

SyncSemaphore *sync_sem_new(unsigned initial,unsigned limit);
bool sync_sem_take(SyncSemaphore *s,bool block);
bool sync_sem_post(SyncSemaphore *s);
void sync_sem_close(SyncSemaphore *s);
void sync_sem_free(SyncSemaphore *s);

SyncBarrier *sync_barrier_new(unsigned participants);
bool sync_arrive(SyncBarrier *b);
void sync_barrier_abort(SyncBarrier *b);
void sync_barrier_free(SyncBarrier *b);

/* Immutable snapshot. Retain only from a live reference. */
SyncBuffer *sync_buffer_copy(const void *src,size_t bytes);
bool sync_retain(SyncBuffer *b);
void sync_release(SyncBuffer *b);
const void *sync_data(const SyncBuffer *b);
size_t sync_size(const SyncBuffer *b);
size_t sync_bytes(void);
#endif
