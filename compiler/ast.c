#include "sun.h"
static void node(int id){
    Expr e=tree[id];
    const char *kind=e.first!=e.head?"call":tok[e.head].kind==Num?"integer":
        in_words(e.head,"true false")?"boolean":"name";
    printf("{\"kind\":\"%s\",\"value\":",kind);
    token_json(e.head);
    printf(",\"type\":\"%s\",\"start\":%d,\"end\":%d,\"args\":[",
           type_name(e.type),tok[e.first].a,tok[e.last].b);
    for(int a=e.child;a;a=tree[a].next){
        if(a!=e.child) putchar(',');
        node(a);
    }
    printf("]}");
}
void dump_ast(void){
    putchar('[');
    for(int i=0;i<no;i++){
        Op o=ops[i];
        if(i) putchar(',');
        printf("{\"name\":"); token_json(o.name);
        printf(",\"public\":%s,\"out\":\"%s\",\"fields\":[",o.pub?"true":"false",type_name(o.out));
        for(int j=0;j<o.count;j++){
            Field f=fields[o.first+j];
            if(j) putchar(',');
            printf("{\"name\":"); token_json(f.name);
            printf(",\"type\":\"%s\"",type_name(f.type));
            if(f.expr){printf(",\"let\":");node(f.expr);}
            putchar('}');
        }
        printf("],\"give\":"); node(o.result); putchar('}');
    }
    putchar(']');
}
