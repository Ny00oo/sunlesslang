#include "packer.h"
#include "values.h"
#include "winhost.h"

// The driver expects a root-first DFS with exactly one LF between modules.
// Its ReadAll limit is 1 MiB even though general host I/O allows 8 MiB.
enum { MODULE_LIMIT=1024, PATH_CAP=4096 };
typedef struct {
    char seen[MODULE_LIMIT][NAMECAP];
    size_t count,used;
    unsigned char bytes[BYTES+1];
    char root[PATH_CAP];
} Pack;

static const struct {const char *name,*source;} builtin_modules[]={
#include "stdlib.inc"
};

static bool start(unsigned char c){
    return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||c=='_';
}
static bool more(unsigned char c){return start(c)||(c>='0'&&c<='9');}
static const char *skip(const char *p){
    for(;;){
        p+=strspn(p," \t\r\n");
        if(*p!='#') return p;
        p+=strcspn(p,"\n");
    }
}
static bool keyword(const char **at,const char *word){
    const char *p=skip(*at);
    size_t n=strlen(word);
    if(strncmp(p,word,n)||more((unsigned char)p[n])) return false;
    *at=p+n;
    return true;
}
static bool name(const char **at,char *dest,bool dotted){
    const char *p=skip(*at);
    size_t n=0;
    for(;;){
        if(!start((unsigned char)*p)) return false;
        while(more((unsigned char)*p)){
            if(n>=NAMECAP-1) return false;
            dest[n++]=*p++;
        }
        p=skip(p);
        if(!dotted||*p!='.') break;
        if(n>=NAMECAP-1) return false;
        dest[n++]='.';
        p=skip(p+1);
    }
    dest[n]=0;
    *at=p;
    return true;
}

static char *load_source(const char *path,size_t room){
    void *fd=NULL;
    if(win_open(path,&fd)) return NULL;
    uint64_t size;
    int64_t sec,ns;
    char *buf=NULL;
    if(!win_info(fd,&size,&sec,&ns)&&size&&size<=room){
        buf=malloc((size_t)size+1);
        if(buf){
            size_t n=0;
            while(n<size){
                int got=win_read(fd,(unsigned char *)buf+n,(size_t)size-n,false,0);
                if(got<=0) break;
                n+=(size_t)got;
            }
            unsigned char extra;
            buf[n]=0;
            if(n!=size||win_read(fd,&extra,1,false,0)!=0||memchr(buf,0,n)||!valid_utf8(buf)){
                free(buf);
                buf=NULL;
            }
        }
    }
    win_close(fd);
    return buf;
}

static bool visit(Pack *pack,const char *text,const char *expected,int depth);
static bool dependency(Pack *pack,const char *module,int depth){
    for(size_t i=0;i<pack->count;i++) if(!strcmp(pack->seen[i],module)) return true;
    for(size_t i=0;i<sizeof builtin_modules/sizeof *builtin_modules;i++)
        if(!strcmp(builtin_modules[i].name,module))
            return visit(pack,builtin_modules[i].source,module,depth);
    if(!strncmp(module,"std.",4)) return false;
    size_t n=strlen(pack->root),len=strlen(module);
    if(n+len+5>PATH_CAP) return false;
    char path[PATH_CAP];
    memcpy(path,pack->root,n);
    for(size_t i=0;i<len;i++) path[n+i]=module[i]=='.'?'/':module[i];
    memcpy(path+n+len,".sun",5);
    char *src=load_source(path,BYTES-pack->used);
    bool ok=src&&visit(pack,src,module,depth);
    free(src);
    return ok;
}

static bool visit(Pack *pack,const char *text,const char *expected,int depth){
    if(depth>DEPTH||pack->count==MODULE_LIMIT) return false;
    const char *p=text;
    if(!strncmp(p,"\xef\xbb\xbf",3)) p+=3;
    char *module=pack->seen[pack->count];
    if(!keyword(&p,"module")||!name(&p,module,true)||(expected&&strcmp(expected,module))) return false;
    // Engine/Physics.sun declaring Engine.Physics resolves Engine.* from
    // the same project root as App.sun, without accepting parent segments.
    if(!expected){
        const char *last=strrchr(module,'.');
        if(last){
            size_t prefix=(size_t)(last-module)+1,root=strlen(pack->root);
            if(root>=prefix&&(root==prefix||pack->root[root-prefix-1]=='/')){
                size_t i=0;
                while(i<prefix&&pack->root[root-prefix+i]==(module[i]=='.'?'/':module[i])) i++;
                if(i==prefix) pack->root[root-prefix]=0;
            }
        }
    }
    size_t n=strlen(text);
    if(pack->count){
        if(pack->used==BYTES) return false;
        pack->bytes[pack->used++]='\n';
    }
    if(n>BYTES-pack->used) return false;
    memcpy(pack->bytes+pack->used,text,n);
    pack->used+=n;
    pack->count++;
    while(keyword(&p,"use")){
        char target[NAMECAP],alias[NAMECAP];
        if(!name(&p,target,true)||!keyword(&p,"as")||!name(&p,alias,false)||
           !dependency(pack,target,depth+1)) return false;
    }
    return true;
}

bool sunless_pack_sources(const char *entry,const char *bundle){
    if(strlen(entry)>=PATH_CAP) return false;
    Pack *pack=calloc(1,sizeof *pack);
    if(!pack) return false;
    const char *slash=strrchr(entry,'/');
    if(slash) memcpy(pack->root,entry,(size_t)(slash-entry)+1);
    char *src=load_source(entry,BYTES);
    bool ok=src&&visit(pack,src,NULL,0)&&write_asset(bundle,pack->bytes,pack->used)==0;
    free(src);
    free(pack);
    return ok;
}
