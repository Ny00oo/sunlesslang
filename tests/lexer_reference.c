// Test-only projection. All lexical decisions and positions come from lexer.c.
#include "sun.h"
bool m2=true,m3=true,extended;
static const char *failure,*detail;
static int failed_at;

void error_at(const char *code,int pos,const char *msg){
    failure=code;detail=msg;failed_at=pos;
}

static void span(Token t){
    printf("\"startByte\":%d,\"endByte\":%d,\"line\":%d,\"column\":%d}",t.a,t.b,t.line,t.col);
}

int main(int argc,char **argv){
    if(argc!=2||!load(argv[1])) return 2;
    bool ok=lex();
    if(ok!=(failure==NULL)||(!ok&&failed_at!=nt)) return 3;
    printf("{\"tag\":\"Ok\",\"values\":[{\"tokens\":[");
    for(int i=1;i<=nt-!ok;i++){
        Token t=tok[i];
        if(t.a<0||t.b<t.a||t.b>size) return 4;
        printf("%s{\"kind\":%d,\"text\":{\"hex\":\"",i==1?"":",",(int)t.kind);
        for(int p=t.a;p<t.b;p++) printf("%02x",(unsigned char)src[p]);
        printf("\"},");
        span(t);
    }
    printf("],\"diagnostic\":{\"tag\":\"%s\",\"values\":[",ok?"None":"Some");
    if(!ok){
        printf("{\"code\":\"%s\",\"message\":\"%s\",",failure,detail);
        span(tok[failed_at]);
    }
    puts("]}}]}");
    return ferror(stdout)?5:0;
}
