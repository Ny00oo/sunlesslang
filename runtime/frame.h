#ifndef SUNLESS_FRAME_H
#define SUNLESS_FRAME_H
#include <stdint.h>
#include <stdbool.h>

// Borrowed, top-down XRGB8888. Stride is measured in pixels.
// The backend owns the storage and synchronizes drawing with presentation.
typedef struct {
    const uint32_t *pixels;
    int width,height,stride;
} FrameView;

// Writable during a CPU draw pass only. The backend must finish pending
// writes before returning and keep the storage alive until the pass ends.
typedef struct {
    uint32_t *pixels;
    int width,height,stride;
} FrameSurface;
typedef struct {
    void *context;
    bool (*acquire)(void *,FrameSurface *);
} FrameSource;

typedef struct {
    void *context;
    bool (*clock)(void *,int64_t *ticks);
    bool (*wait)(void *,int64_t ticks,int64_t hz);
    bool (*pump)(void *); // false on close
    bool (*present)(void *,FrameView);
} FrameHost;

typedef struct { int64_t hz,previous,deadline,carry; } FrameClock;
bool frame_start(FrameClock *state,const FrameHost *host,int64_t hz);
// Positive elapsed milliseconds, 0 on close, -1 on failure. Stop on <= 0.
int frame_next(FrameClock *state,const FrameHost *host,FrameView view);
#endif
