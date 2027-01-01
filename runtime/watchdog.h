#ifndef SUNLESS_WATCHDOG_H
#define SUNLESS_WATCHDOG_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Stateless monotonic clock, also usable by isolated VM contexts.
bool watch_now_ms(uint64_t *ms);

// Single active guest. Only the VM thread changes counters or tears down state.
enum { WATCH_CHUNK=65536 };
bool watch_start(uint64_t ms,uint64_t calls,uint64_t bytes);
int watch_command(bool paused);
void watch_end(void);
const char *watch_poll(void);
const char *watch_native(void);
const char *watch_native_many(uint64_t count);
bool watch_allow(size_t requested);
bool watch_charge(size_t transferred);
size_t watch_chunk(size_t requested);
#ifdef _WIN32
void *watch_timer(void);
#endif
#endif
