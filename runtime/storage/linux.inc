#include <fcntl.h>
#include <linux/openat2.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

static int directory_fd=-1;
static const char *names[]={"0a","0b","1a","1b","2a","2b","3a","3b"};
static const char pending[]="pending";

static int pinned(int parent,const char *name,int flags){
    struct open_how how={.flags=flags|O_CLOEXEC,
        .resolve=RESOLVE_NO_SYMLINKS|(parent==AT_FDCWD?0:RESOLVE_BENEATH|RESOLVE_NO_XDEV)};
    return (int)syscall(SYS_openat2,parent,name,&how,sizeof how);
}
void banks_close(void){
    if(directory_fd>=0) close(directory_fd);
    directory_fd=-1;
}
int banks_open(const char *root,const char *directory){
    int parent=pinned(AT_FDCWD,root,O_RDONLY|O_DIRECTORY);
    if(parent<0) return errno;
    int err=0;
    if(mkdirat(parent,directory,0700)&&errno!=EEXIST) err=errno;
    if(!err){
        directory_fd=pinned(parent,directory,O_RDONLY|O_DIRECTORY);
        if(directory_fd<0||flock(directory_fd,LOCK_EX|LOCK_NB)) err=errno;
    }
    close(parent);
    struct stat st;
    if(!err&&(fstat(directory_fd,&st)||st.st_uid!=geteuid()||(st.st_mode&077))) err=EACCES;
    if(!err){
        if(!fstatat(directory_fd,pending,&st,AT_SYMLINK_NOFOLLOW)){
            if(!S_ISREG(st.st_mode)||st.st_nlink!=1) err=EACCES;
            else if(unlinkat(directory_fd,pending,0)) err=errno;
        }else if(errno!=ENOENT) err=errno;
    }
    if(err) banks_close();
    return err;
}
int bank_read(unsigned index,SaveBytes *bytes,size_t *size){
    int fd=pinned(directory_fd,names[index],O_RDONLY|O_NONBLOCK|O_NOCTTY);
    if(fd<0) return errno==ENOENT?0:errno;
    struct stat st;
    int err=0;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_nlink!=1||st.st_uid!=geteuid()) err=EACCES;
    else if(st.st_size<0||st.st_size>SAVE_MAX) err=EFBIG;
    else *size=(size_t)st.st_size;
    if(!err&&bytes){
        uint8_t *p=malloc(*size?*size:1);
        *bytes=(SaveBytes){p,*size};
        if(!p) err=ENOMEM;
        for(size_t n=0;!err&&n<*size;){
            size_t chunk=watch_chunk(*size-n);
            if(!watch_allow(chunk)){err=EINTR;break;}
            ssize_t got=read(fd,p+n,chunk);
            if(got<0&&errno==EINTR) continue;
            if(got<=0) err=EIO;
            else if(!watch_charge((size_t)got)) err=EINTR;
            else n+=(size_t)got;
        }
    }
    close(fd);
    return err;
}
int bank_replace(unsigned index,SaveBytes b){
    int fd=openat(directory_fd,pending,O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0) return errno;
    int err=0;
    store_checkpoint("created");
    for(size_t n=0;!err&&n<b.size;){
        size_t chunk=watch_chunk(b.size-n);
        if(!watch_allow(chunk)){err=EINTR;break;}
        ssize_t wrote=write(fd,b.data+n,chunk);
        if(wrote<0&&errno==EINTR) continue;
        if(wrote<=0) err=EIO;
        else if(!watch_charge((size_t)wrote)) err=EINTR;
        else n+=(size_t)wrote;
        if(n<b.size) store_checkpoint("partial");
    }
    if(!err&&fsync(fd)) err=errno;
    if(close(fd)&&!err) err=errno;
    if(!err) store_checkpoint("flushed");
    if(!err&&watch_poll()) err=EINTR;
    if(!err&&renameat(directory_fd,pending,directory_fd,names[index])) err=errno;
    if(err) unlinkat(directory_fd,pending,0);
    else{
        store_checkpoint("published");
        if(fsync(directory_fd)) err=errno;
    }
    return err;
}
