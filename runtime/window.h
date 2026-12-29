#ifndef SUNLESS_WINDOW_H
#define SUNLESS_WINDOW_H
#include <stdbool.h>
#include "input.h"

// One session per window. Backends deliver events synchronously, including
// during creation and display changes. Key numbers follow the Sunless API.
// Supply open, poll and destroy. A failed open cleans up its own resources.
// Optional fullscreen and capture callbacks report whether a change succeeded.
typedef struct {
    void *context;
    bool (*open)(void *);
    bool (*poll)(void *); // false when the native window is gone
    bool (*fullscreen)(void *,bool enable);
    bool (*capture)(void *,bool enable);
    void (*destroy)(void *);
} WindowHost;

typedef struct {
    int left,top,width,height;
} WindowView;

typedef struct {
    WindowHost host;
    InputState input;
    int width,height; // logical drawing size
    bool opened,closed,focused,fullscreen,captured;
    bool keys[256],escape,restart,left,right;
    int x,y,dx,dy;
} WindowState;

bool window_open(WindowState *s);
bool window_poll(WindowState *s);
void window_closed(WindowState *s);
void window_destroy(WindowState *s);
bool window_toggle(WindowState *s);
bool window_capture(WindowState *s,bool enabled);
void window_focus(WindowState *s,bool focused);
void window_changed(WindowState *s);
bool window_key(WindowState *s,int key,bool pressed);
bool window_down(const WindowState *s,int key);
WindowView window_view(const WindowState *s,int width,int height);
void window_leave(WindowState *s);
void window_pointer(WindowState *s,WindowView v,int x,int y,bool left,bool right);
void window_motion(WindowState *s,int dx,int dy);
#endif
