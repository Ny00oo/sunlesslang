// Linked only into the test executable. Simulate stale stat sizes and I/O faults
// for the input fixture, leaving source and bytecode reads untouched.
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern int __real_fstat(int,struct stat *);
extern ssize_t __real_pread(int,void *,size_t,off_t);
extern ssize_t __real_read(int,void *,size_t);
extern void *__real_realloc(void *,size_t);
static int target=-1,calls,allocs;
static const char *fault;

int __wrap_fstat(int fd,struct stat *st){
    int rc=__real_fstat(fd,st);
    struct stat input;
    if(rc||stat("data/input",&input)||st->st_ino!=input.st_ino||st->st_dev!=input.st_dev) return rc;
    fault=getenv("READ_FAULT");
    if(!fault) return rc;
    target=fd;
    calls=allocs=0;
    const char *size=getenv("STAT_SIZE");
    if(size) st->st_size=(off_t)strtoll(size,NULL,10);
    return rc;
}
static int prepare_read(int fd,size_t *n){
    if(fd==target){
        calls++;
        if(!strcmp(fault,"interrupt")&&(calls==1||calls==3)){errno=EINTR;return -1;}
        if(!strcmp(fault,"error")&&calls==2){errno=EIO;return -1;}
        if((!strcmp(fault,"error")||!strcmp(fault,"short"))&&*n>2) *n=2;
    }
    return 0;
}
ssize_t __wrap_read(int fd,void *buf,size_t n){
    if(prepare_read(fd,&n)) return -1;
    return __real_read(fd,buf,n);
}
ssize_t __wrap_pread(int fd,void *buf,size_t n,off_t offset){
    if(prepare_read(fd,&n)) return -1;
    if(fd==target && ((!strcmp(fault,"second_run") && offset==60) ||
                      (!strcmp(fault,"balanced_right") && offset==92) ||
                      (!strcmp(fault,"third_run") && offset==44))){
        errno=EIO;
        return -1;
    }
    ssize_t got=__real_pread(fd,buf,n,offset);
    // Mutate only the private fixture after the header has been read.
    if(fd==target&&offset==0&&got==28){
        if(!strcmp(fault,"swap")&&rename("data/replacement","data/input")) abort();
        if(!strcmp(fault,"truncate")&&truncate("data/input",28)) abort();
        if(!strcmp(fault,"touch")){
            struct timespec ts[2]={{0,UTIME_OMIT},{123456789,0}};
            if(utimensat(AT_FDCWD,"data/input",ts,0)) abort();
        }
    }
    return got;
}
void *__wrap_realloc(void *ptr,size_t n){
    if(target>=0){
        allocs++;
        if((allocs==1&&!strcmp(fault,"initial"))||(allocs==2&&!strcmp(fault,"resize"))){
            errno=ENOMEM;
            return NULL;
        }
    }
    return __real_realloc(ptr,n);
}

// Exercise only the anonymous output used by WriteAll, never stdout/stderr.
extern ssize_t __real_write(int,const void *,size_t);
ssize_t __wrap_write(int fd,const void *buf,size_t n){
    const char *mode=getenv("WRITE_FAULT");
    static unsigned attempts;
    if(fd>2&&mode){
        attempts++;
        if(!strcmp(mode,"retry")&&attempts==1){errno=EINTR;return -1;}
        if(!strcmp(mode,"full")&&attempts==2){errno=ENOSPC;return -1;}
        if(!strcmp(mode,"zero")) return 0;
        if(n>1) n=1;
    }
    return __real_write(fd,buf,n);
}
