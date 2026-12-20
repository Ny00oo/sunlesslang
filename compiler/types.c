#include "sun.h"
void expect(int id,Type want,int related){
    Expr *e=&tree[id];
    if(want && e->type && want!=e->type)
        issue("SL-T001",e->first,e->last,"Type mismatch",
              type_name(want),type_name(e->type),related);
}
Type infer(Op *o,int visible,int id){
    Expr *e=&tree[id];
    int h=e->head;
    if(e->first==h){
        if(tok[h].kind==Num) return e->type=Int;
        if(is(h,"true")||is(h,"false")) return e->type=Bool;
        if(m2){
            if(is(h,"unit")) return e->type=Unit;
            e->slot=lookup(o,h);
            if(e->slot<0){error_at("SL-N001",h,"Unknown binding");return Bad;}
            return e->type=fields[o->first+e->slot].type;
        }
        for(int j=0;j<visible;j++){
            Field f=fields[o->first+j];
            if(same(h,f.name)) return e->type=f.type;
        }
        error_at("SL-N001",h,"Unknown binding");
        return Bad;
    }
    Op *callee=builtin(h)?NULL:resolve(h);
    bool unknown=!callee&&!builtin(h);
    if(unknown) error_at("SL-N001",h,"Unknown operation");
    if(callee&&callee->kind){error_at("SL-F001",h,"Use run for proc or system");return Bad;}
    int n=0,arity=callee?callee->reads:is(h,"if")?3:in_words(h,"not neg")?1:2;
    bool valid=!unknown;
    Type first=Bad;
    for(int a=e->child;a;a=tree[a].next,n++){
        Type got=infer(o,visible,a);
        if(!got) valid=false;
        if(unknown||n>=arity) continue;
        Type want=Int;
        int ref=0;
        if(callee){
            Field f=fields[callee->first+n];
            want=f.type; ref=f.decl;
            if(n>=callee->inputs && (tree[a].head!=tree[a].first || tok[tree[a].head].kind!=Word || protected_name(tree[a].head)))
                error_at("SL-M002",tree[a].head,"read needs a binding");
        }else if(is(h,"if")){
            if(!n) want=Bool;
            else {if(n==1) first=got; want=first;}
        }else if(in_words(h,"and or not")) want=Bool;
        else if(in_words(h,"eq ne")){
            if(!n) first=got;
            want=first;
        }
        expect(a,want,ref);
        if(got!=want) valid=false;
    }
    if(!unknown && n!=arity){
        char w[24],g[24];
        snprintf(w,sizeof w,"%d",arity);
        snprintf(g,sizeof g,"%d",n);
        issue("SL-T002",h,h,"Wrong argument count",w,g,callee?callee->name:0);
        valid=false;
    }
    if(!valid) return Bad;
    return e->type=callee?callee->out:is(h,"if")?first:in_words(h,"eq ne lt gt le ge and or not")?Bool:Int;
}
void check_op(Op *o){
    for(int i=o->inputs;i<o->count;i++){
        Field f=fields[o->first+i];
        infer(o,i,f.expr); expect(f.expr,f.type,f.decl);
    }
    infer(o,o->count,o->result);
    expect(o->result,o->out,o->outdecl);
}
