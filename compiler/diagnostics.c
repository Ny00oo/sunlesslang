#include "sun.h"
#include "../runtime/diagnostic.h"
typedef struct {
    const char *code,*message;
    int a,b,ref;
    char want[256],got[256];
} Issue;
static Issue list[ERRORS];
int errors;
void issue(const char *code,int a,int b,const char *msg,const char *want,const char *got,int ref){
    if(errors==ERRORS) return;
    Issue *d=&list[errors++];
    d->code=code; d->a=a; d->b=b; d->message=msg; d->ref=ref;
    if(want) snprintf(d->want,sizeof d->want,"%s",want);
    if(got) snprintf(d->got,sizeof d->got,"%s",got);
}
void error_at(const char *code,int pos,const char *msg){
    issue(code,pos,pos,msg,NULL,NULL,0);
}
static int compare(const void *x,const void *y){
    const Issue *a=x,*b=y;
    if(a->a!=b->a) return a->a-b->a;
    if(a->b!=b->b) return a->b-b->b;
    return strcmp(a->code,b->code);
}
void token_json(int i){quote(src+tok[i].a,tok[i].b-tok[i].a);}
static void span(int i,int j){
    Module *m=modules+file_id[i];
    putchar('{');
    if(project&&*m->path) printf("\"source\":\"%s\",",m->path);
    printf("\"start\":%d,\"end\":%d,\"line\":%d,\"column\":%d}",
           tok[i].a-m->offset,tok[j].b-m->offset,tok[i].line,tok[i].col);
}
static const char *phase(const Issue *d){
    switch(d->code[3]){
        case 'J':return "project";
        case 'I':return "imports";
        case 'L':return "lexer";
        case 'P':return "parser";
        case 'N':return "resolve";
        case 'G':case 'T':return "types";
        case 'S':case 'F':case 'M':return "access";
        default:return "profile";
    }
}
void report(const char *path,bool json,bool ast){
    qsort(list,(size_t)errors,sizeof *list,compare);
    if(json){
        printf("{\"schema\":1,\"profile\":\"%s\",\"source\":",manifest_mode?"M4.2":project?"M4.1":m3?"M3":m2?"M2":"M1");
        quote(path,(int)strlen(path));
        printf(",\"snapshotId\":\"%s\",\"ok\":%s,\"diagnostics\":[",snapshot,errors?"false":"true");
    }
    for(int i=0;i<errors;i++){
        Issue *d=&list[i];
        Token t=tok[d->a],r=tok[d->ref];
        if(!i){
            char detail[1024];
            snprintf(detail,sizeof detail,"%s%s%s%s%s",d->message,*d->want?" expected ":"",d->want,*d->got?", got ":"",d->got);
            diag_error("CHECK_ERROR",d->code,detail,"Inspect the indicated declaration or expression and its types.");
            diag_site(project&&*modules[file_id[d->a]].path?modules[file_id[d->a]].path:path,t.line,t.col);
        }
        if(!json){
            fprintf(stderr,"%s:%d:%d %s %s",project&&*modules[file_id[d->a]].path?modules[file_id[d->a]].path:path,t.line,t.col,d->code,d->message);
            if(*d->want) fprintf(stderr," expected %s",d->want);
            if(*d->got) fprintf(stderr,", got %s",d->got);
            if(d->ref&&project) fprintf(stderr," (see %s:%d:%d)",modules[file_id[d->ref]].path,r.line,r.col);
            else if(d->ref) fprintf(stderr," (see %d:%d)",r.line,r.col);
            fputc('\n',stderr);
            continue;
        }
        printf("%s{\"code\":\"%s\",\"phase\":\"%s\",\"severity\":\"error\",\"message\":\"%s\",\"span\":",
            i?",":"",d->code,phase(d),d->message);
        span(d->a,d->b);
        if(*d->want) printf(",\"expected\":\"%s\"",d->want);
        if(*d->got) printf(",\"actual\":\"%s\"",d->got);
        if(d->ref){printf(",\"related\":");span(d->ref,d->ref);}
        putchar('}');
    }
    if(json) putchar(']');
    bool warnings=false;
    if(project&&!errors) for(int i=0;i<no;i++){
        Op o=ops[i];
        unsigned unused=o.fx&~o.used_fx;
        if(!unused||o.host) continue;
        const char *names=(const char *[]){"","console.write","fs.read","console.write, fs.read",
            "fs.write","console.write, fs.write","fs.read, fs.write","console.write, fs.read, fs.write"}[unused];
        if(json){
            printf("%s{\"code\":\"SL-F003\",\"message\":\"Unused %s\",\"span\":",
                   warnings?",":",\"warnings\":[",names);
            span(o.name,o.name);putchar('}');
            warnings=true;
        }else fprintf(stderr,"%s:%d:%d SL-F003 warning: unused %s\n",
                      modules[file_id[o.name]].path,tok[o.name].line,tok[o.name].col,names);
    }
    if(json){
        if(warnings) putchar(']');
        if(ast){printf(",\"operations\":"); dump_ast();}
        puts("}");
    }else if(!errors&&type_template_count){
        int instances=0;
        for(int i=FirstUser;i<ntypes;i++) if(data[i].family) instances++;
        printf("OK  M4.8  %d type templates, %d type specializations, %d concrete operations\n",
               type_template_count,instances,no);
    }else if(!errors&&template_count){
        int instances=0;
        for(int i=0;i<no;i++) if(ops[i].instance) instances++;
        printf("OK  %s  %d declarations, %d templates, %d specializations\n",
               manifest_mode?"M4.2":"M4.1",no-instances+template_count,template_count,instances);
    }else if(!errors) printf(manifest_mode?"OK  M4.2  %d declarations\n":project?"OK  M4.1  %d declarations\n":m3?"OK  M3  %d declarations\n":m2?"OK  M2  %d declarations\n":"OK  M1  %d op\n",no);
}
