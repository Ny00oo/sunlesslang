#include "packer.h"
#include "diagnostic.h"
#include "values.h"
#include "winhost.h"

// The driver expects a root-first DFS with exactly one LF between modules.
// Its ReadAll limit is 1 MiB even though general host I/O allows 8 MiB.
enum { MODULE_LIMIT=1024, PATH_CAP=4096 };
typedef struct {
    char seen[MODULE_LIMIT][NAMECAP];
    size_t count,used,offset[MODULE_LIMIT];
    bool directory_api;
    const char *entry;
    unsigned char bytes[BYTES+1];
    char root[PATH_CAP];
} Pack;

static Pack *bundle_map;
static size_t token_offset[LIMIT+1],tokens;

void cli_release_map(void){
    free(bundle_map);
    bundle_map=NULL;
    tokens=0;
}

static void source_at(size_t index,int line,int col){
    Pack *p=bundle_map;
    if(!index){diag_site(p->entry,line,col);return;}
    const char *module=p->seen[index];
    if(!strncmp(module,"std.",4)){diag_site(module,line,col);return;}
    char path[PATH_CAP];
    size_t n=strlen(p->root);
    if(n+strlen(module)+5>sizeof path) return;
    memcpy(path,p->root,n);
    while(*module){
        path[n++]=*module=='.'?'/':*module;
        module++;
    }
    memcpy(path+n,".sun",5);
    diag_site(path,line,col);
}

void cli_trace_site(const char *fn,int line,int col){
    if(!bundle_map) return;
    size_t best=0,len=0;
    for(size_t i=1;i<bundle_map->count;i++){
        const char *m=bundle_map->seen[i];
        size_t n=strlen(m);
        if(n>len&&!strncmp(m,fn,n)&&fn[n]=='.'){best=i;len=n;}
    }
    source_at(best,line,col);
}

static void fault_at(size_t byte){
    Pack *p=bundle_map;
    if(!p||byte>p->used) return;
    size_t index=0;
    while(index+1<p->count&&p->offset[index+1]<=byte) index++;
    size_t start=p->offset[index];
    if(byte-start>=3&&!memcmp(p->bytes+start,"\xef\xbb\xbf",3)) start+=3;
    int line=1,col=1;
    for(size_t i=start;i<byte;i++){
        if(p->bytes[i]=='\n'){line++;col=1;}else col++;
    }
    source_at(index,line,col);
    fprintf(stderr,"%s:%d:%d: ",index?p->seen[index]:p->entry,line,col);
}

// Only called on direct returns into the trusted embedded Driver.Compile.
// Capture byte offsets while Parser.Tokens still owns the token objects.
// The driver returns only an IoError number after dropping its analysis state.
void cli_phase(const char *name,Object *state,Value result){
    if(!state||!bundle_map) return;
    Value *v=state->values;
    int id=0;
    size_t index=0;
    const char *code_id=NULL,*message=NULL;
    char symbol[24];
    if(!strcmp(name,"Parser.Tokens")&&state->count==5){
        if(v[0].i>=0){
            Object *list=result.obj;
            if(!list||list->count<0||list->count>LIMIT+1) return;
            for(int i=0;i<list->count;i++){
                Object *t=list->values[i].obj;
                if(!t||t->count!=3) return;
                token_offset[tokens++]=(size_t)t->values[1].u;
            }
            return;
        }
        code_id=v[0].i==-10?"SL-V001":"SL-L001";
        message="Lexer rejected the source token or token limit";
        fault_at((size_t)v[1].u);
    }else if(!strcmp(name,"Parser.Forest")&&state->count==4&&v[1].i){
        code_id=v[1].i==900?"SL-V001":"SL-P001";
        message="Unexpected token or incomplete declaration";
        index=(size_t)v[0].u;
    }else if(!strcmp(name,"Graph.Bind")&&state->count==2&&v[0].i){
        id=(int)v[0].i;
        snprintf(symbol,sizeof symbol,"SL-I%03d",id);
        code_id=id==7?"SL-N001":id==9?"SL-V001":symbol;
        message="Module binding failed. Check imports, aliases and exported names";
        index=(size_t)v[1].u;
    }else if(!strcmp(name,"Types.Analyze")&&state->count==13&&v[0].i){
        // Keep in sync with compiler_sun/Check.sun, Code.
        id=(int)v[0].i;
        int group=id/100;
        if(group<1||group>7) group=0;
        snprintf(symbol,sizeof symbol,"SL-%c%03d","VNTMFGSI"[group],id%100);
        code_id=group?symbol:"SL-V001";
        static const char *const errors_by_group[]={"Compiler limit exceeded","Unresolved or duplicate name",
            "Type mismatch, wrong argument count or unhandled result","Ownership or move violation",
            "Undeclared effect","Invalid generic type or constraint","Invalid access or scope","Invalid import visibility"};
        message=errors_by_group[group];
        index=(size_t)v[1].u;
    }else return;
    if(index<tokens) fault_at(token_offset[index]);
    fprintf(stderr,"%s: %s\n",code_id,message);
    diag_error("COMPILE_ERROR",code_id,message,"Inspect the indicated token and its declaration.");
}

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
// Scan identifiers, not comments, quoted text or substrings. The std.fs
// profile must not change when a README-style example is added to a header.
static bool uses_directory_api(const char *p){
    while(*(p=skip(p))){
        if(*p=='"'){
            p++;
            while(*p&&*p!='"'){
                if(*p=='\\'&&p[1]) p++;
                p++;
            }
            if(*p) p++;
        }else if(start((unsigned char)*p)){
            const char *word=p++;
            while(more((unsigned char)*p)) p++;
            if((p-word==7&&!memcmp(word,"ListDir",7))||
               (p-word==6&&!memcmp(word,"NameAt",6))) return true;
        }else p++;
    }
    return false;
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
    if(win_open(path,&fd)){
        diag_error("IO_ERROR","SL-C001","Cannot open source file","Check the source path and imported module paths.");
        diag_site(path,0,0);
        return NULL;
    }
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
    if(buf){
        // Translate only leading launcher metadata, preserving byte offsets.
        char *p=buf+(strncmp(buf,"\xef\xbb\xbf",3)?0:3);
        while(!strncmp(p,"// Title:",9)||!strncmp(p,"// Description:",15)||!strncmp(p,"// Permissions:",15)){
            p[0]='#';p[1]=' ';
            p+=strcspn(p,"\n");
            if(*p) p++;
        }
    }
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
    if(strncmp(module,"std.",4)&&uses_directory_api(text)) pack->directory_api=true;
    size_t n=strlen(text);
    if(pack->count){
        if(pack->used==BYTES) return false;
        pack->bytes[pack->used++]='\n';
    }
    if(n>BYTES-pack->used) return false;
    pack->offset[pack->count]=pack->used;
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

// Preserve the frozen SLB4 graph for programs using only byte I/O.
static void select_fs_interface(Pack *p){
    if(p->directory_api) return;
    for(size_t i=0;i<p->count;i++){
        if(strcmp(p->seen[i],"std.fs")) continue;
        size_t end=i+1<p->count?p->offset[i+1]-1:p->used;
        const char *tail=strstr((const char *)p->bytes+p->offset[i],"pub proc ListDir ");
        if(!tail) return;
        size_t off=(size_t)(tail-(const char *)p->bytes);
        if(off>=end) return;
        memmove(p->bytes+off,p->bytes+end,p->used-end+1);
        p->used-=end-off;
        for(size_t j=i+1;j<p->count;j++) p->offset[j]-=end-off;
        return;
    }
}

bool sunless_pack_sources(const char *entry,const char *bundle){
    if(strlen(entry)>=PATH_CAP) return false;
    Pack *pack=calloc(1,sizeof *pack);
    if(!pack) return false;
    const char *slash=strrchr(entry,'/');
    if(slash) memcpy(pack->root,entry,(size_t)(slash-entry)+1);
    char *src=load_source(entry,BYTES);
    bool ok=src&&visit(pack,src,NULL,0);
    if(ok){
        select_fs_interface(pack);
        ok=write_asset(bundle,pack->bytes,pack->used)==0;
    }
    free(src);
    if(ok){pack->entry=entry;bundle_map=pack;}
    else free(pack);
    return ok;
}
