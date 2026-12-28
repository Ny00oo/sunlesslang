#define _GNU_SOURCE
#include "values.h"
#include "watchdog.h"
#include "storage/store.h"
#include <errno.h>
#ifdef _WIN32
#include "winhost.h"
#else
#include <fcntl.h>
#include <dirent.h>
#include <linux/openat2.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

// Keep the directory capability stable across project discovery and chdir.
static int root=-1;
bool grant_read(const char *dir){
    root=open(dir,O_PATH|O_CLOEXEC|O_DIRECTORY|O_NOFOLLOW);
    return root>=0;
}
bool read_allowed(void){return root>=0;}

#endif

// Sunless paths are portable relative names, independent of host syntax.
static bool relative_path(const char *s){
    if(strpbrk(s,"\\:")) return false;
    for(const unsigned char *p=(const unsigned char *)s;*p;p++)
        if(*p<32||*p==127) return false;
    for(;;){
        size_t n=strcspn(s,"/");
        if(!n||(n==1&&s[0]=='.')||(n==2&&!memcmp(s,"..",2))) return false;
        if(!s[n]) return true;
        s+=n+1;
    }
}
int list_directory(const char *path,int (*accept)(void *,const char *),void *context){
    if(!read_allowed()||(strcmp(path,".")&&!relative_path(path))) return EACCES;
#ifdef _WIN32
    return win_list(path,accept,context);
#else
    struct open_how how={.flags=O_RDONLY|O_DIRECTORY|O_CLOEXEC,
        .resolve=RESOLVE_BENEATH|RESOLVE_NO_SYMLINKS|RESOLVE_NO_XDEV};
    int fd=(int)syscall(SYS_openat2,root,path,&how,sizeof how);
    if(fd<0) return errno;
    DIR *dir=fdopendir(fd);
    if(!dir){int err=errno;close(fd);return err;}
    int err=0;
    while(!err){
        errno=0;
        if(watch_poll()){err=EINTR;break;}
        struct dirent *entry=readdir(dir);
        if(!entry){err=errno;break;}
        const char *name=entry->d_name;
        struct stat st;
        if(!relative_path(name)||!valid_utf8(name)) continue;
        if(fstatat(fd,name,&st,AT_SYMLINK_NOFOLLOW)<0){
            if(errno!=ENOENT) err=errno;
        }else if(S_ISREG(st.st_mode)) err=accept(context,name);
    }
    closedir(dir);
    return err;
#endif
}

static size_t direct_bytes,probe_bytes,resizes,opened,closed,read_at_calls;
#ifdef SUNLESS_CLI
void cli_reset_files(void){direct_bytes=probe_bytes=resizes=opened=closed=read_at_calls=0;}
#endif
void profile_files_json(void){
    fprintf(stderr,"\"files\":{\"read_at_calls\":%zu,\"readers_opened\":%zu,"
            "\"readers_closed\":%zu,\"direct_bytes\":%zu,\"probe_bytes\":%zu,"
            "\"file_resizes\":%zu}",read_at_calls,opened,closed,direct_bytes,probe_bytes,resizes);
}
void profile_file_reads(void){
    fprintf(stderr,"read_at_calls=%zu\n",read_at_calls);
    fprintf(stderr,"readers_opened=%zu readers_closed=%zu\n",opened,closed);
    fprintf(stderr,"direct_bytes=%zu probe_bytes=%zu file_resizes=%zu\n",
            direct_bytes,probe_bytes,resizes);
}

enum { FILE_CAP=8*1024*1024 };
#ifdef _WIN32
#define close_file win_close
#define open_asset win_open
#define file_info win_info
#define read_chunk win_read
#else
static int open_asset(const char *name,int *out){
    if(root<0) return EACCES;
    struct open_how how={
        .flags=O_RDONLY|O_CLOEXEC|O_NONBLOCK|O_NOCTTY,
        .resolve=RESOLVE_BENEATH|RESOLVE_NO_SYMLINKS|RESOLVE_NO_XDEV
    };
    int fd=(int)syscall(SYS_openat2,root,name,&how,sizeof how);
    if(fd<0) return errno;
    *out=fd;
    return 0;
}

static void close_file(int fd){close(fd);}
static int file_info(int fd,uint64_t *size,int64_t *sec,int64_t *nsec){
    struct stat st;
    if(fstat(fd,&st)) return errno;
    if(!S_ISREG(st.st_mode)) return EINVAL;
    if(st.st_size<0) return EFBIG;
    *size=(uint64_t)st.st_size;
    *sec=st.st_mtim.tv_sec;
    *nsec=st.st_mtim.tv_nsec;
    return 0;
}
static int read_chunk(int fd,unsigned char *p,size_t n,bool range,uint64_t offset){
    return (int)(range?pread(fd,p,n,(off_t)offset):read(fd,p,n));
}
_Static_assert(sizeof(off_t)>=8,"ReadRange requires 64-bit file offsets");
#endif

static int read_range(FileHandle fd,uint64_t size,FileRead req,Type type,Value *out){
    if(req.count>FILE_CAP) return EFBIG;
    if(req.offset>INT64_MAX) return EOVERFLOW;
    // The full interval must fit the observed signed file size before adding.
    if(req.offset>size||req.count>size-req.offset) return ERANGE;
    size_t count=(size_t)req.count,n=0;
    unsigned char *p=resize_file_bytes(out,type,count);
    if(!p) return ENOMEM;
    while(n<count){
        if(!watch_allow(1)) return EINTR;
        int got=read_chunk(fd,p+n,watch_chunk(count-n),true,req.offset+n);
        if(got<0){
            if(errno==EINTR) continue;
            return errno;
        }
        if(!got) return ERANGE;
        if(!watch_charge((size_t)got)) return EINTR;
        direct_bytes+=(size_t)got;
        n+=(size_t)got;
    }
    return 0;
}

static int read_regular(FileHandle fd,FileRead req,Type type,Value *out){
    uint64_t size;
    int64_t sec,nsec;
    int err=file_info(fd,&size,&sec,&nsec);
    if(err) return err;
    if(req.range) return read_range(fd,size,req,type,out);
    size_t limit=req.count>FILE_CAP?FILE_CAP:(size_t)req.count;
    if(size>limit) return EFBIG;
    size_t cap=(size_t)size,n=0;
    unsigned char *p=resize_file_bytes(out,type,cap);
    if(!p) return ENOMEM;
    for(;;){
        // A one-byte probe distinguishes EOF from growth, even at the limit.
        unsigned char extra;
        bool full=n==cap;
        if(!watch_allow(full?0:1)) return EINTR;
        int got=read_chunk(fd,full?&extra:p+n,full?1:watch_chunk(cap-n),false,0);
        if(got<0){
            if(errno==EINTR) continue;
            return errno;
        }
        if(!got) break;
        if(!watch_charge((size_t)got)) return EINTR;
        if(full){
            probe_bytes++;
            if(n==limit) return EFBIG;
            size_t remaining=limit-cap;
            cap+=remaining<65536?remaining:65536;
            p=resize_file_bytes(out,type,cap);
            if(!p) return ENOMEM;
            resizes++;
            p[n++]=extra;
        }else{
            direct_bytes+=(size_t)got;
            n+=(size_t)got;
        }
    }
    // Never expose unused bytes after a short read or speculative growth.
    if(n!=cap){
        if(!resize_file_bytes(out,type,n)) return ENOMEM;
        resizes++;
    }
    return 0;
}
int read_asset(const char *name,FileRead request,Type type,Value *out){
    if(!strncmp(name,"save:",5)&&store_active()&&!write_allowed()){
        if(request.range) return EACCES;
        uint8_t *p=NULL;
        size_t n=0;
        int err=store_load(name,request.count,&p,&n);
        if(err) return err;
        unsigned char *dst=resize_file_bytes(out,type,n);
        if(dst) memcpy(dst,p,n);
        free(p);
        return dst?0:ENOMEM;
    }
    if(!read_allowed()||!relative_path(name)) return EACCES;
    FileHandle fd=0;
    int err=open_asset(name,&fd);
    if(err) return err;
    err=read_regular(fd,request,type,out);
    close_file(fd);
    if(err) clear(out);
    return err;
}

int reader_open(const char *name,Reader *r){
    if(!relative_path(name)) return EACCES;
    FileHandle fd=0;
    int err=open_asset(name,&fd);
    if(err) return err;
    err=file_info(fd,&r->size,&r->sec,&r->nsec);
    if(err){close_file(fd);return err;}
    r->fd=fd;
    opened++;
    return 0;
}
void reader_close(const Reader *r){
    close_file(r->fd);
    closed++;
}
int reader_check(const Reader *r){
    uint64_t size;
    int64_t sec,nsec;
    int err=file_info(r->fd,&size,&sec,&nsec);
    if(err) return err;
    if(size!=r->size||sec!=r->sec||nsec!=r->nsec){
#ifdef _WIN32
        return EIO;
#else
        return ESTALE;
#endif
    }
    return 0;
}
int reader_at(const Reader *r,uint64_t offset,uint64_t count,Type type,Value *out){
    read_at_calls++;
    int err=reader_check(r);
    if(err) return err;
    err=read_range(r->fd,r->size,(FileRead){true,offset,count},type,out);
    int status=reader_check(r);
    if(status) err=status;
    if(err) clear(out);
    return err;
}

#ifndef _WIN32
// A separate, pinned capability. Never follow symlinks, including in the grant.
static int output_root=-1;
bool write_allowed(void){return output_root>=0;}
bool grant_write(const char *dir){
    struct open_how how={.flags=O_PATH|O_CLOEXEC|O_DIRECTORY,.resolve=RESOLVE_NO_SYMLINKS};
    if(write_allowed()) return false;
    output_root=(int)syscall(SYS_openat2,AT_FDCWD,dir,&how,sizeof how);
    return write_allowed();
}

#endif
int write_asset(const char *name,const unsigned char *data,size_t size){
    if(!write_allowed()&&store_active()) return store_put(name,data,size);
    if(!write_allowed()||!relative_path(name)) return EACCES;
    if(size>FILE_CAP) return EFBIG;
    if(strlen(name)>=4096) return ENAMETOOLONG;
#ifdef _WIN32
    return win_write(name,data,size);
#else
    // Publish only a complete new inode. No named temporary or truncation window.
    char parent[4096]=".";
    const char *base=strrchr(name,'/');
    if(base){
        size_t n=(size_t)(base-name);
        memcpy(parent,name,n);parent[n]=0;base++;
    }else base=name;
    struct open_how how={.flags=O_PATH|O_DIRECTORY|O_CLOEXEC,
        .resolve=RESOLVE_BENEATH|RESOLVE_NO_SYMLINKS|RESOLVE_NO_XDEV};
    int dir=(int)syscall(SYS_openat2,output_root,parent,&how,sizeof how);
    if(dir<0) return errno;
    int fd=openat(dir,".",O_TMPFILE|O_WRONLY|O_CLOEXEC,0600);
    int err=fd<0?errno:0;
    for(size_t n=0;!err&&n<size;){
        size_t chunk=watch_chunk(size-n);
        if(!watch_allow(chunk)){err=EINTR;break;}
        ssize_t written=write(fd,data+n,chunk);
        if(written<0&&errno==EINTR) continue;
        if(written<=0){err=written<0?errno:EIO;break;}
        if(!watch_charge((size_t)written)){err=EINTR;break;}
        n+=(size_t)written;
    }
    if(!err&&watch_poll()) err=EINTR;
    if(!err&&fsync(fd)) err=errno;
    if(!err&&watch_poll()) err=EINTR;
    if(!err&&linkat(fd,"",dir,base,AT_EMPTY_PATH)) err=errno;
    if(fd>=0) close(fd);
    close(dir);
    return err;
#endif
}
