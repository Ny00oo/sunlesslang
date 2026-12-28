// M4.2 directory commands for the Linux reference compiler.
#define _GNU_SOURCE
#include "project.h"
#include "vm.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <openssl/sha.h>

#define MANIFEST "Sunless.project"
enum { FORMAT, NAME, KIND, EDITION, SOURCE, MODULE, KEYS };
static char raw[4096+64],fields_text[KEYS][192];
static size_t length;
static int line=1;

static bool identifiers(const char *s,char separator){
    bool first=true;
    for(;*s;s++){
        if(*s==separator&&!first){first=true;continue;}
        if(!(*s=='_'||(*s>='A'&&*s<='Z')||(*s>='a'&&*s<='z')||
             (!first&&*s>='0'&&*s<='9'))) return false;
        first=false;
    }
    return !first;
}
static bool init(const char *name,bool lib){
    if(strlen(name)>63||!identifiers(name,0)||mkdir(name,0755)||chdir(name)||mkdir("src",0755))
        return false;
    FILE *f=fopen(MANIFEST,"wx");
    if(!f) return false;
    int n=fprintf(f,"format 1\nname %s\nkind %s\nedition 0.4\nsource src\nmodule %s\n",
                  name,lib?"lib":"app",lib?"Lib":"App");
    if(fclose(f)||n<0) return false;
    f=fopen(lib?"src/Lib.sun":"src/App.sun","wx");
    if(!f) return false;
    n=fputs(lib?"module Lib\npub op Identity in [x:I32] read [] edit [] fx [] out I32\n  give x\nend\n":
        "module App\npub proc Main in [] read [] edit [] fx [] out I32\n  do\n  give 0\nend\n",f);
    return fclose(f)==0&&n>=0;
}
static int discover(void){
    struct stat here,parent;
    for(;;){
        int fd=open(MANIFEST,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
        if(fd>=0) return fd;
        if(errno!=ENOENT||stat(".",&here)||stat("..",&parent)||
           (here.st_dev==parent.st_dev&&here.st_ino==parent.st_ino)||chdir("..")) return -1;
    }
}
static bool parse_config(FILE *f){
    const char *names[]={"format","name","kind","edition","source","module"};
    length=fread(raw,1,4097,f);
    if(ferror(f)||!length||length>4096||memchr(raw,0,length)) return false;
    char copy[4097],*next=copy;
    memcpy(copy,raw,length);
    copy[length]=0;
    for(;next;line++){
        char *row=strsep(&next,"\n"),*save;
        char *key=strtok_r(row," \t\r",&save);
        if(!key||*key=='#') continue;
        char *v=strtok_r(NULL," \t\r",&save);
        if(!v||strlen(v)>191||strtok_r(NULL," \t\r",&save)) return false;
        int k=0;
        while(k<KEYS&&strcmp(key,names[k])) k++;
        if(k==KEYS||*fields_text[k]) return false;
        strcpy(fields_text[k],v);
    }
    return !strcmp(fields_text[FORMAT],"1")&&!strcmp(fields_text[EDITION],"0.4")&&
        (!strcmp(fields_text[KIND],"lib")||!strcmp(fields_text[KIND],"app"))&&
        strlen(fields_text[NAME])<=63&&identifiers(fields_text[NAME],0)&&
        (!strcmp(fields_text[SOURCE],".")||identifiers(fields_text[SOURCE],'/'))&&
        identifiers(fields_text[MODULE],'.');
}
static int fail(const char *code,const char *msg,int status,bool json){
    tok[0]=(Token){.line=line,.col=1};
    error_at(code,0,msg);
    report(MANIFEST,json,false);
    return status;
}
static bool same_file(const char *file){
    int fd=open(file,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    struct stat st;
    if(fd<0) return false;
    FILE *f=fdopen(fd,"rb"),*ref=fopen("out","rb");
    bool ok=f&&ref&&!fstat(fd,&st)&&S_ISREG(st.st_mode);
    while(ok){
        int c=fgetc(ref);
        if(c!=fgetc(f)){ok=false;break;}
        if(c==EOF){ok=!ferror(f)&&!ferror(ref);break;}
    }
    if(f) fclose(f);else close(fd);
    if(ref) fclose(ref);
    return ok;
}
static bool publish(const char *file){
    if(mkdir("build",0755)&&errno!=EEXIST) return false;
    int fd=open("build",O_NOFOLLOW|O_DIRECTORY|O_RDONLY);
    if(fd<0) return false;
    bool ok=fchdir(fd)==0;
    close(fd);
    char tmp[]=".sunless-XXXXXX";
    if(!ok||!mkdtemp(tmp)||chdir(tmp)) return false;
    if(save_module("out")){
        char target[160];
        snprintf(target,sizeof target,"../%s",file);
        ok=!link("out",target)||(errno==EEXIST&&same_file(target));
        unlink("out");
    }else ok=false;
    if(chdir("..")||rmdir(tmp)) return false;
    return ok;
}
int project_command(int argc,char **argv){
    const char *cmd=argv[1];
    bool json=argc==3&&!strcmp(argv[2],"--json");
    bool inspect=!strcmp(cmd,"project"),check=!strcmp(cmd,"check"),run=!strcmp(cmd,"run");
    if(!strcmp(cmd,"init")){
        if((argc==3||(argc==4&&!strcmp(argv[3],"--lib")))&&init(argv[2],argc==4)) return 0;
        fputs("SL-J001 Cannot initialize project\n",stderr);
        return 2;
    }
    if(inspect&&!json) return 2;
    m2=m3=manifest_mode=true;
    memset(snapshot,'0',64);
    int fd=discover();
    FILE *f=fd<0?NULL:fdopen(fd,"r");
    if(!f){
        if(fd>=0) close(fd);
        return fail("SL-J001","Cannot open project",2,json);
    }
    bool valid=parse_config(f);
    fclose(f);
    if(!valid) return fail("SL-J002","Invalid project manifest",1,json);
    line=1;
    bool app=!strcmp(fields_text[KIND],"app");
    source_root=fields_text[SOURCE];
    char path[400];
    snprintf(path,sizeof path,"%s/%s.sun",source_root,fields_text[MODULE]);
    for(char *p=path+strlen(source_root)+1;p<path+strlen(path)-4;p++) if(*p=='.') *p='/';
    struct stat st;
    for(char *p=path;*p;p++) if(*p=='/'){
        *p=0;
        if(lstat(path,&st)||!S_ISDIR(st.st_mode)) return fail("SL-J003","Invalid source directory",1,json);
        *p='/';
    }
    if(lstat(path,&st)||!S_ISREG(st.st_mode)||!load(path))
        return fail("SL-J003","Invalid entry file",1,json);
    if(!load_project(path,true)||errors){report(path,json,false);return 1;}
    unsigned char hash[32];
    memcpy(raw+length,snapshot,64);
    if(!SHA256((unsigned char*)raw,length+64,hash)) return 2;
    for(int j=0;j<32;j++) snprintf(snapshot+2*j,3,"%02x",hash[j]);
    Op *entry=NULL;
    for(int i=0;i<no;i++){
        Op *o=ops+i;
        if(!file_id[o->name]&&is(o->name,"Main")&&o->pub&&o->kind==Proc&&!o->params&&o->out==Int)
            entry=o;
    }
    if(app&&!entry) return fail("SL-J004","Expected public Main procedure returning I32",1,json);
    if(check){report(path,json,false);return 0;}
    char output[160];
    snprintf(output,sizeof output,"build/%.63s-%s.slb",fields_text[NAME],snapshot);
    if(inspect){
        printf("{\"profile\":\"M4.2\",\"name\":\"%s\",\"kind\":\"%s\",\"edition\":\"0.4\","
               "\"source\":\"%s\",\"module\":\"%s\",\"entryPoint\":%s,\"entryEffects\":[%s],\"output\":",
               fields_text[NAME],fields_text[KIND],source_root,fields_text[MODULE],
               app?"\"Main\"":"null",app?effect_list(entry->fx):"");
        if(no) quote(output,(int)strlen(output));else fputs("null",stdout);
        fputs(",\"graph\":",stdout);
        graph_json();
        puts("}");
        return 0;
    }
    if(!no||(run&&!app)) return fail("SL-J005","No executable entry",1,false);
    if(!emit_module()||!lower()||!verify()) return 3;
    if(run) return execute_main();
    if(!publish(output+6)) return fail("SL-J007","Cannot publish module",2,false);
    puts(output);
    return 0;
}
