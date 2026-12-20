#include "sun.h"
#include "utf8.h"
#include <ctype.h>
Token tok[LIMIT+2];
int nt;

bool is(int i,const char *s){
    Token t=tok[i];
    return t.b-t.a==(int)strlen(s) && !memcmp(src+t.a,s,strlen(s));
}
bool same(int i,int j){
    Token a=tok[i],b=tok[j];
    return a.b-a.a==b.b-b.a && !memcmp(src+a.a,src+b.a,(size_t)(a.b-a.a));
}
bool in_words(int i,const char *list){
    Token t=tok[i];
    for(const char *p=list;*p;){
        int n=(int)strcspn(p," ");
        if(n==t.b-t.a && !memcmp(p,src+t.a,(size_t)n)) return true;
        p+=n;
        if(*p) ++p;
    }
    return false;
}
bool builtin(int i){return (m3&&in_words(i,"make with get tag match take byteLength list append length at toBytes"))||in_words(i,"add sub mul eq")||(m2&&in_words(i,"if div rem neg min max ne lt le gt ge not and or"));}
bool protected_name(int i){
    return in_words(i,"_ as async await const do edit else end false for from fx get give group if in let make match module next op out proc pub read record requires return run set spawn system tag take true try types unit until use value var variant when while with "
        "I8 I16 I32 I64 U8 U16 U32 U64 F32 F64 Bool Rune Unit Text Bytes ByteView FileReader List Task Option Result IoError TaskError "
        "add sub mul eq div rem neg min max ne lt le gt ge not and or band bor bxor bnot shl shr checkedAdd checkedSub checkedMul checkedDiv convert length at byteLength list append toBytes");
}

static bool reject(int p,int n,int line,int col,const char *code,const char *msg){
    tok[++nt]=(Token){p,p+n,line,col,End};
    error_at(code,nt,msg);
    return false;
}
static bool letter(unsigned char c){return isalpha(c)||c=='_';}
bool lex(void){return lex_from(0);}
bool lex_from(int start){
    int p=start,line=1,col=1,first=nt;
    bool comment=false;
    if(size-start>=3 && !memcmp(src+start,"\xef\xbb\xbf",3)) p+=3;
    while(p<size){
        int w=width(src+p,size-p);
        if(!w) return reject(p,1,line,col,"SL-L001","Invalid UTF-8 or NUL");
        unsigned char c=src[p];
        if(c=='\r'||c=='\n'){
            if(c=='\r' && src[p+1]!='\n') return reject(p,1,line,col,"SL-L001","Bare CR");
            p+=c=='\r'?2:1;
            line++; col=1; comment=false; continue;
        }
        if(c=='#') comment=true;
        if(comment||c==' '||c=='\t'){p+=w; col++; continue;}
        if(nt==LIMIT||nt-first==FILE_TOKENS) return reject(p,w,line,col,"SL-V001","Token limit exceeded");
        int a=p;
        Kind k=Sym;
        if(letter(c)){
            k=Word;
            do {p++;} while(letter(src[p])||isdigit((unsigned char)src[p]));
        }else if(isdigit(c)||(c=='-' && isdigit((unsigned char)src[p+1]))){
            k=Num;
            if(c=='-') p++;
            int start=p;
            while(isdigit((unsigned char)src[p])) p++;
            if((p-start>1 && src[start]=='0')||letter(src[p]))
                return reject(a,p-a,line,col,"SL-L001","Invalid integer");
            if(src[p]=='.'){
                if(!m3) return reject(a,p-a,line,col,"SL-V001","Decimal not supported in this profile");
                extended=true; k=Decimal; p++;
                if(!isdigit((unsigned char)src[p])) return reject(a,p-a,line,col,"SL-L001","Missing decimal digits");
                while(isdigit((unsigned char)src[p])) p++;
                if(letter(src[p])) return reject(a,p-a,line,col,"SL-L001","Invalid decimal");
            }
        }else if(c=='"'){
            if(!m3) return reject(p,1,line,col,"SL-V001","Text not supported in this profile");
            extended=true; k=String; p++;
            int chars=1;
            while(p<size && src[p]!='"'){
                int n=width(src+p,size-p);
                if(!n||(unsigned char)src[p]<32) return reject(p,1,line,col+chars,"SL-L001","Invalid text");
                if(src[p]=='\\'){
                    if(p+1>=size||!src[p+1]||!strchr("\\\"nrt",src[p+1]))
                        return reject(p,1,line,col+chars,"SL-L001","Invalid escape");
                    n=2;chars++;
                }
                chars++;p+=n;
            }
            if(p==size) return reject(a,1,line,col,"SL-L001","Unclosed string");
            p++;col+=chars+1-(p-a);
        }
        else if(strchr("()[]:.<>,",c)) p+=c==':'&&src[p+1]=='='?2:1;
        else return reject(p,w,line,col,"SL-L001","Invalid character");
        tok[++nt]=(Token){a,p,line,col,k};
        col+=p-a;
    }
    tok[++nt]=(Token){p,p,line,col,End};
    return true;
}
