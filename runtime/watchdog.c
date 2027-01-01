#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "watchdog.h"
#ifdef _WIN32
#ifndef SUNLESS_WIN_CHECK
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static HANDLE timer;
void *watch_timer(void){return timer;}
#endif
#else
#include <time.h>
#include <errno.h>
#include <poll.h>
#include <unistd.h>
#endif

static struct {
    uint64_t timeout,start,calls,bytes;
    bool count_calls,count_bytes;
    const char *failure;
} guard;

bool watch_now_ms(uint64_t *ms){
#if defined(SUNLESS_WIN_CHECK)
    (void)ms;
    return false;
#elif defined(_WIN32)
    *ms=GetTickCount64();
    return true;
#else
    struct timespec now;
    if(clock_gettime(CLOCK_MONOTONIC,&now)) return false;
    *ms=(uint64_t)now.tv_sec*1000+(uint64_t)now.tv_nsec/1000000;
    return true;
#endif
}

void watch_end(void){
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
    if(timer) CloseHandle(timer);
    timer=NULL;
#endif
    guard.timeout=0;
    guard.count_calls=guard.count_bytes=false;
    guard.failure=NULL;
}

bool watch_start(uint64_t ms,uint64_t calls,uint64_t bytes){
    watch_end();
    guard.calls=calls;
    guard.bytes=bytes;
    guard.count_calls=calls!=0;
    guard.count_bytes=bytes!=0;
    guard.timeout=ms;
    if(!ms) return true;
#ifdef _WIN32
#ifdef SUNLESS_WIN_CHECK
    return false;
#else
    // Manual reset: the deadline stays visible to both poll and timed waits.
    guard.start=GetTickCount64();
    if(ms>INT64_MAX/10000) return true; // use elapsed ticks for extreme limits
    timer=CreateWaitableTimerW(NULL,TRUE,NULL);
    LARGE_INTEGER due;
    due.QuadPart=-(int64_t)ms*10000;
    return timer&&SetWaitableTimer(timer,&due,0,NULL,NULL,FALSE);
#endif
#else
    return watch_now_ms(&guard.start);
#endif
}

const char *watch_poll(void){
    if(guard.failure||!guard.timeout) return guard.failure;
    bool expired=false;
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
    if(timer){
        DWORD status=WaitForSingleObject(timer,0);
        if(status==WAIT_FAILED) guard.failure="SL-R008 clock unavailable";
        expired=status==WAIT_OBJECT_0;
    }else expired=GetTickCount64()-guard.start>=guard.timeout;
#elif !defined(_WIN32)
    uint64_t now;
    if(!watch_now_ms(&now)) guard.failure="SL-R008 clock unavailable";
    else expired=now-guard.start>=guard.timeout;
#endif
    if(expired) guard.failure="SL-R007 execution timeout";
    return guard.failure;
}

const char *watch_native(void){return watch_native_many(1);}

const char *watch_native_many(uint64_t count){
    if(!watch_poll()&&guard.count_calls){
        if(count>guard.calls) guard.failure="SL-R009 native call budget exceeded";
        else guard.calls-=count;
    }
    return guard.failure;
}

bool watch_allow(size_t n){
    if(watch_poll()) return false;
    if(!guard.count_bytes) return true;
    if(n>guard.bytes){
        guard.failure="SL-R010 file transfer budget exceeded";
        return false;
    }
    return true;
}

bool watch_charge(size_t n){
    if(!watch_allow(n)) return false;
    if(guard.count_bytes) guard.bytes-=n;
    return true;
}

size_t watch_chunk(size_t n){
    if(n>WATCH_CHUNK) n=WATCH_CHUNK;
    if(guard.count_bytes&&n>guard.bytes)
        return guard.bytes?(size_t)guard.bytes:1; // permit the EOF probe
    return n;
}

// Poll a private supervisor pipe between VM slices. EOF means owner exit.
int watch_command(bool paused){
#ifdef SUNLESS_WIN_CHECK
    (void)paused;
    return 'X';
#elif defined(_WIN32)
    HANDLE pipe=GetStdHandle(STD_INPUT_HANDLE);
    DWORD available=0,n=0;
    unsigned char byte;
    if(!PeekNamedPipe(pipe,NULL,0,NULL,&available,NULL)) return 'X';
    if(!available){
        if(paused) Sleep(15);
        return 0;
    }
    return ReadFile(pipe,&byte,1,&n,NULL)&&n==1?byte:'X';
#else
    struct pollfd input={STDIN_FILENO,POLLIN,0};
    int ready=poll(&input,1,paused?15:0);
    if(!ready||(ready<0&&errno==EINTR)) return 0;
    unsigned char byte;
    return ready>0&&read(STDIN_FILENO,&byte,1)==1?byte:'X';
#endif
}
