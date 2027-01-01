#ifndef SUNLESS_BACKGROUND_H
#define SUNLESS_BACKGROUND_H
#include "sync.h"

// Owner keeps the payload alive until completion. Workers only publish state.
typedef struct Background {
    struct Background *next;
    bool (*prepare)(struct Background *);
    SyncAtomic cancel,state;
} Background;
enum { BG_PENDING, BG_READY, BG_FAILED };
bool background_start(Background *work);
void background_finish(Background *work,bool cancel);
#endif
