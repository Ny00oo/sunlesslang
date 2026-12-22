#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include "diagnostic.h"
#include "vm.h"
#include <time.h>
#include <errno.h>

typedef struct { char name[NAMECAP]; int pc,line,col; } Site;
static struct {
    const char *command,*input,*category;
    char hint[256];
    char code[48],message[4352],source[4096];
    int line,col,count;
    Site stack[FRAMES];
} failure;

void diag_input(const char *command,const char *path){
    failure.command=command;
    failure.input=path;
}

void diag_error(const char *category,const char *code,const char *message,const char *hint){
    if(failure.category) return; // Cleanup must not hide the original error.
    failure.category=failure.command&&!strncmp(failure.command,"check",5)&&
        !strcmp(category,"COMPILE_ERROR")?"CHECK_ERROR":category;
    snprintf(failure.hint,sizeof failure.hint,"%s",hint);
    snprintf(failure.code,sizeof failure.code,"%s",code);
    snprintf(failure.message,sizeof failure.message,"%s",message);
}

void diag_site(const char *path,int line,int column){
    if(path) snprintf(failure.source,sizeof failure.source,"%s",path);
    failure.line=line;
    failure.col=column;
}

void diag_frame(const char *name,int pc,int line,int column){
    if(failure.count==FRAMES) return;
    if(!failure.count) diag_site(NULL,line,column);
    Site *s=&failure.stack[failure.count++];
    snprintf(s->name,sizeof s->name,"%s",name);
    s->pc=pc;s->line=line;s->col=column;
}

typedef struct {char *p;size_t n,cap;bool failed;} Buffer;
static void append(Buffer *b,const char *s){
    size_t n=strlen(s);
    if(b->failed) return;
    if(n>8388608-b->n){b->failed=true;return;}
    if(b->n+n>b->cap){
        size_t cap=2*(b->n+n)+512;
        char *p=realloc(b->p,cap);
        if(!p){b->failed=true;return;}
        b->p=p;b->cap=cap;
    }
    memcpy(b->p+b->n,s,n);
    b->n+=n;
}
static void number(Buffer *b,int n){
    char tmp[32];
    snprintf(tmp,sizeof tmp,"%d",n);
    append(b,tmp);
}
static void string_field(Buffer *b,const char *s){
    if(!s){append(b,"null");return;}
    append(b,"\"");
    while(*s){
        unsigned char c=(unsigned char)*s++;
        char part[8]={(char)c,0};
        if(c<32||c=='"'||c=='\\') snprintf(part,sizeof part,"\\u%04x",(unsigned)c);
        append(b,part);
    }
    append(b,"\"");
}
static void location(Buffer *b,int line,int col){
    append(b,",\"line\":");
    if(line>0) number(b,line); else append(b,"null");
    append(b,",\"column\":");
    if(col>0) number(b,col); else append(b,"null");
}

#ifndef _WIN32
static void append_log(const char *leaf,const char *record,size_t bytes){
    if(mkdir("error",0700)&&errno!=EEXIST) return;
    int dir=open("error",O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    if(dir<0) return;
    int fd=openat(dir,leaf,O_WRONLY|O_APPEND|O_CREAT|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
    close(dir);
    if(fd<0) return;
    struct stat st;
    struct flock lock={.l_type=F_WRLCK,.l_whence=SEEK_SET};
    if(!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_nlink==1&&st.st_uid==geteuid()&&
       !fcntl(fd,F_SETLKW,&lock)){
        while(bytes){
            ssize_t n=write(fd,record,bytes);
            if(n<0&&errno==EINTR) continue;
            if(n<=0) break;
            record+=n;bytes-=(size_t)n;
        }
    }
    close(fd);
}
#endif

void diag_finish(int argc,char **argv,int status){
    if(!status) return;
    if(!failure.category){
        if(status==2) diag_error("CLI_ERROR","USAGE","Invalid command or arguments","Check the command syntax and option order.");
        else diag_error("RUNTIME_ERROR","EXIT_STATUS","Command returned a nonzero status","Inspect the entry point and exit status.");
    }
    time_t now=time(NULL);
    struct tm *local=localtime(&now);
    char stamp[32],leaf[32];
    if(!local||!strftime(stamp,sizeof stamp,"%Y-%m-%d %H:%M:%S",local)||
       !strftime(leaf,sizeof leaf,"log_%Y-%m-%d.log",local)) return;
    Buffer b={0};
    append(&b,"{\"timestamp\":");string_field(&b,stamp);
    append(&b,",\"argv\":[");
    for(int i=0;i<argc;i++){
        if(i) append(&b,",");
        string_field(&b,argv[i]);
    }
    append(&b,"],\"command\":");string_field(&b,failure.command);
    append(&b,",\"exit\":");number(&b,status);
    append(&b,",\"category\":");string_field(&b,failure.category);
    append(&b,",\"code\":");string_field(&b,failure.code);
    append(&b,",\"message\":");string_field(&b,failure.message);
    append(&b,",\"input\":");string_field(&b,failure.input);
    append(&b,",\"source\":");string_field(&b,*failure.source?failure.source:NULL);
    location(&b,failure.line,failure.col);
    append(&b,",\"trace\":[");
    for(int i=0;i<failure.count;i++){
        Site *s=&failure.stack[i];
        if(i) append(&b,",");
        append(&b,"{\"function\":");string_field(&b,s->name);
        append(&b,",\"pc\":");number(&b,s->pc);
        location(&b,s->line,s->col);
        append(&b,"}");
    }
    append(&b,"],\"hint\":");string_field(&b,failure.hint);
    append(&b,"}\n");
    if(!b.failed){
#ifdef _WIN32
        win_append_log(leaf,b.p,b.n);
#else
        append_log(leaf,b.p,b.n);
#endif
    }
    free(b.p);
}
