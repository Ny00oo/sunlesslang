#define _XOPEN_SOURCE 700
#include "sun.h"
#include <fcntl.h>
#include <limits.h>
#include <openssl/evp.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

Module modules[MODULES];
int module_count,file_id[LIMIT+2],qualifier[LIMIT+2];
int type_token[MAXTYPE];
bool manifest_mode;
bool type_public[MAXTYPE],project;
const char *source_root;
typedef struct {int owner,alias,target;} Import;
static Import imports[IMPORTS];
static int edges,rootfd=-1,order[MODULES],ordered;
static char cycle[MODULES*MODNAME+MODULES*4+32];

static bool problem(const char *code,int token,const char *msg){
    error_at(code,token,msg);
    return false;
}
static bool part(int i){
    return tok[i].kind==Word&&!protected_name(i);
}
static bool path_at(int *idx,char *out){
    int len=0;
    for(;;){
        int i=*idx;
        if(!part(i)) return problem("SL-P001",i,"Expected module name");
        int n=tok[i].b-tok[i].a;
        if(len+n+1>=MODNAME) return problem("SL-V001",i,"Module name too long");
        if(len) out[len++]='.';
        memcpy(out+len,src+tok[i].a,(size_t)n);
        len+=n;out[len]=0;
        (*idx)++;
        if(!is(*idx,".")) return true;
        (*idx)++;
    }
}
static void file_path(Module *m){
    strcpy(m->path,m->name);
    for(char *s=m->path;*s;s++) if(*s=='.') *s='/';
    strcat(m->path,".sun");
}
static bool reserved(const char *s){
    return !strcmp(s,"std")||!strncmp(s,"std.",4);
}
static bool header(int id){
    Module *m=modules+id;
    int p=m->first;
    if(!is(p,"module")) return problem("SL-P001",p,"Expected module declaration");
    p++;
    char declared[MODNAME];
    if(!path_at(&p,declared)) return false;
    if(id&&strcmp(declared,m->name)){
        issue("SL-I002",m->first+1,p-1,"Module path mismatch",m->name,declared,0);
        return false;
    }
    strcpy(m->name,declared);file_path(m);
    m->body=p;
    return true;
}
// Resolve each component relative to an open directory. Imports cannot follow
// symlinks, contain parent traversal, or wait on a FIFO.
static int open_source(const char *path){
    char rel[MODNAME+5];strcpy(rel,path);
    int dir=dup(rootfd);
    char *start=rel,*slash;
    while(dir>=0&&(slash=strchr(start,'/'))){
        *slash=0;
        int next=openat(dir,start,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
        close(dir);dir=next;start=slash+1;
    }
    if(dir<0) return -1;
    int fd=openat(dir,start,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    close(dir);
    struct stat st;
    if(fd>=0&&(fstat(fd,&st)||!S_ISREG(st.st_mode))){close(fd);return -1;}
    return fd;
}
static bool read_dependency(int id,int token){
    Module *m=modules+id;
    if(size>=BYTES||nt>=LIMIT) return problem("SL-V001",token,"Project input limit");
    const char *standard=standard_source(m->name);
    m->offset=++size;
    int n;
    bool ok=true;
    if(standard){
        n=(int)strlen(standard);
        if(n>BYTES-size) return problem("SL-V001",token,"Project exceeds 1 MiB");
        memcpy(src+size,standard,(size_t)n);
    }else{
        int fd=open_source(m->path);
        if(fd<0){issue("SL-I001",token,token,"Missing or inaccessible module",m->path,NULL,0);return false;}
        FILE *f=fdopen(fd,"rb");
        if(!f){close(fd);return problem("SL-I001",token,"Cannot open module");}
        n=(int)fread(src+size,1,(size_t)(BYTES-size+1),f);
        ok=!ferror(f);
        fclose(f);
        if(!ok||size+n>BYTES) return problem("SL-V001",token,"Project exceeds 1 MiB");
    }
    m->length=n;size+=n;
    m->first=nt+1;
    ok=lex_from(m->offset);
    m->last=nt;
    for(int i=m->first;i<=nt;i++) file_id[i]=id;
    return ok&&header(id);
}
static bool visit(int id){
    Module *m=modules+id;
    m->status=1;
    int p=m->body;
    while(is(p,"use")){
        int start=++p;
        char name[MODNAME];
        if(!path_at(&p,name)) return false;
        if(reserved(name)&&!standard_source(name)) return problem("SL-I008",start,"Reserved std namespace");
        if(!is(p,"as")) return problem("SL-P001",p,"Import requires as");
        if(!part(++p)) return problem("SL-P001",p,"Expected import alias");
        int alias=p++;
        for(int i=0;i<edges;i++) if(imports[i].owner==id&&same(alias,imports[i].alias)){
            issue("SL-I004",alias,alias,"Duplicate alias",NULL,NULL,imports[i].alias);
            return false;
        }
        if(edges==IMPORTS) return problem("SL-V001",start,"Import limit");
        int target=0;
        while(target<module_count&&strcasecmp(modules[target].name,name)) target++;
        if(target==module_count){
            if(target==MODULES) return problem("SL-V001",start,"Module limit");
            module_count++;
            strcpy(modules[target].name,name);
            file_path(modules+target);
            if(!read_dependency(target,start)) return false;
        }else if(strcmp(modules[target].name,name)){
            return problem("SL-I007",start,"Case collision in module paths");
        }
        imports[edges++]=(Import){id,alias,target};
        if(modules[target].status==1){
            strcpy(cycle,"Import cycle: ");
            for(int j=target;j<module_count;j++) if(modules[j].status==1){
                strcat(cycle,modules[j].name);strcat(cycle," -> ");
            }
            strcat(cycle,name);
            return problem("SL-I003",start,cycle);
        }
        if(!modules[target].status&&!visit(target)) return false;
    }
    m->body=p;
    m->status=2;
    order[ordered++]=id;
    return true;
}
int imported(int alias){
    for(int i=0;i<edges;i++)
        if(imports[i].owner==file_id[alias]&&same(alias,imports[i].alias)) return imports[i].target;
    return -1;
}
int symbol_module(int token){
    return qualifier[token]?imported(qualifier[token]):file_id[token];
}
bool symbol_name(char *buf,int cap,int token){
    int id=file_id[token];
    Token t=tok[token];
    int n=snprintf(buf,(size_t)cap,"%s%s%.*s",id?modules[id].name:"",id?".":"",t.b-t.a,src+t.a);
    return n>=0&&n<cap;
}
bool public_type(Type t){
    if(t<FirstUser) return true;
    if(data[t].element) return public_type(data[t].element);
    if(data[t].family) return data[t].exported;
    if(t<(Type)MAXTYPE&&type_token[t]) return type_public[t];
    Data *d=data+t;
    for(int j=0;j<d->count;j++)
        for(int k=0;k<d->arms[j].count;k++) if(!public_type(d->arms[j].types[k])) return false;
    return true;
}
static bool fingerprint(void){
    // Hash ordered module identifiers and raw source bytes, independent of host paths.
    EVP_MD_CTX *ctx=EVP_MD_CTX_new();
    bool ok=ctx&&EVP_DigestInit_ex(ctx,EVP_sha256(),NULL);
    for(int i=0;i<module_count&&ok;i++){
        Module *m=modules+i;
        char prefix[MODNAME+32];
        int n=snprintf(prefix,sizeof prefix,"%s:%d:",m->name,m->length);
        ok=EVP_DigestUpdate(ctx,prefix,(size_t)n)&&
           EVP_DigestUpdate(ctx,src+m->offset,(size_t)m->length);
    }
    unsigned char hash[32];
    ok=ok&&EVP_DigestFinal_ex(ctx,hash,NULL);
    EVP_MD_CTX_free(ctx);
    if(ok) for(int j=0;j<32;j++) snprintf(snapshot+2*j,3,"%02x",hash[j]);
    return ok;
}
bool load_project(const char *entry,bool strict){
    project=strict||source_root;
    if(!lex()) return false;
    int i=1;
    if(is(i,"module")){
        i++;
        if(part(i)){i++;while(is(i,".")&&part(i+1)) i+=2;}
    }
    if(!strict&&!source_root&&!is(i,"use")){
        for(int j=i;j<nt;j++)
            if(in_words(j,"IoError Bytes ByteView FileReader types")||(j+2<nt&&is(j,"fx")&&is(j+1,"[")&&!is(j+2,"]"))){
                strict=true;break;
            }
        if(!strict){parse();analyze();return !errors;}
    }
    project=true;module_count=1;
    Module *m=modules;
    m->first=1;m->last=nt;m->length=size;
    if(!header(0)) return false;
    if(reserved(m->name)) return problem("SL-I008",2,"Reserved std namespace");
    char absolute[PATH_MAX],root[PATH_MAX];
    if(!realpath(entry,absolute)) return problem("SL-I002",2,"Entry path unavailable");
    if(source_root){
        if(!realpath(source_root,root)) return problem("SL-I002",2,"Invalid source root");
    }else{
        strcpy(root,absolute);
        char *slash=strrchr(root,'/');
        if(slash==root) slash[1]=0;else *slash=0;
    }
    char expected[PATH_MAX+MODNAME+8];
    snprintf(expected,sizeof expected,"%s%s%.*s",root,strcmp(root,"/")?"/":"",MODNAME+4,m->path);
    bool alias=false;
#ifdef SUNLESS_X11
    // A standalone game may be renamed (e.g. Benchmark_easy.sun declares Game).
    // Only the already loaded entry may differ. Never redirect an import.
    alias=!source_root&&!strchr(m->path,'/')&&strlen(absolute)>4&&
          !strcmp(absolute+strlen(absolute)-4,".sun");
#endif
    if(!alias&&strcmp(expected,absolute)){
        issue("SL-I002",2,2,"Entry does not match root and module path",m->path,NULL,0);
        *m->path=0;
        return false;
    }
    rootfd=open(root,O_RDONLY|O_DIRECTORY);
    if(rootfd<0) return problem("SL-I001",2,"Cannot open source root");
    bool ok=visit(0);
    close(rootfd);
    if(!ok) return false;
    // Keep the original module fingerprint for legacy std.fs clients.
    bool directory_api=false;
    Module *fs=NULL;
    for(int j=0;j<ordered;j++){
        Module *u=modules+order[j];
        if(!strcmp(u->name,"std.fs")) fs=u;
        if(!standard_source(u->name)){
            for(int t=u->first;t<u->last;t++)
                if(in_words(t,"ListDir NameAt")) directory_api=true;
        }
    }
    if(fs&&!directory_api){
        for(int t=fs->body;t<fs->last;t++) if(is(t,"ListDir")){
            fs->last=t-2;
            fs->length=tok[fs->last].a-fs->offset;
            tok[fs->last].b=tok[fs->last].a;
            tok[fs->last].kind=End;
            break;
        }
    }
    if(!fingerprint()) return problem("SL-I001",2,"Cannot hash module graph");
    int end=nt;
    for(int j=0;j<ordered;j++){
        Module *u=modules+order[j];
        nt=u->last;
        parse_from(u->body);
        if(errors) break;
    }
    nt=end;
    if(!errors) analyze();
    return !errors;
}
void graph_json(void){
    printf("{\"snapshotId\":\"%s\",\"modules\":[",snapshot);
    for(int j=0;j<ordered;j++){
        int id=order[j];
        Module *m=modules+id;
        printf("%s{\"name\":\"%s\",\"file\":\"%s\",%s\"imports\":[",j?",":"",m->name,m->path,
               standard_source(m->name)?"\"builtin\":true,":"");
        bool comma=false;
        for(int k=0;k<edges;k++) if(imports[k].owner==id){
            printf("%s{\"alias\":",comma?",":"");
            token_json(imports[k].alias);
            printf(",\"module\":\"%s\"}",modules[imports[k].target].name);
            comma=true;
        }
        printf("]}");
    }
    if(template_count){
        printf("],\"specializations\":[");
        bool comma=false;
        for(int i=0;i<no;i++) if(ops[i].instance){
            char full[NAMECAP];
            if(!operation_name(full,ops[i].name,ops[i].arity,ops[i].types)) continue;
            if(comma) putchar(',');
            quote(full,(int)strlen(full));
            comma=true;
        }
    }
    if(type_template_count){
        type_graph_json(true);
        type_graph_json(false);
    }
    puts("]}");
}
