#include "sun.h"
#include "utf8.h"

// Layout and text helpers shared by the standalone VM and the C seed.
Data data[SYMBOL_END];
int ntypes=FirstUser;
bool extended;
bool copyable(Type t){return t<FirstUser?t!=Text:data[t].copy;}
bool floating(Type t){return t==Real||t==Double;}
const char *type_name(Type type){
    if(type>=FirstUser) return data[type].name;
    if(type==Text) return "Text";
    if(type==U64) return "U64";
    if(floating(type)) return type==Real?"F32":"F64";
    return type==Int?"I32":type==Bool?"Bool":type==Unit?"Unit":"unknown";
}
bool valid_utf8(const char *s){
    int n=(int)strlen(s);
    while(n){
        int step=width(s,n);
        if(!step) return false;
        s+=step;
        n-=step;
    }
    return true;
}
void quote(const char *s,int len){
    putchar('"');
    for(int i=0;i<len;i++){
        unsigned char c=s[i];
        if(c<32) printf("\\u%04x",c);
        else{if(c=='"'||c=='\\') putchar('\\'); putchar(c);}
    }
    putchar('"');
}
