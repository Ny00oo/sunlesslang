#include "sun.h"

int lookup(Op *o,int name){
    for(int i=0;i<o->count;i++){
        Field *f=&fields[o->first+i];
        if(f->active&&same(f->name,name)) return i;
    }
    return -1;
}
static void bind(Op *o,int i,bool mut){
    Field *f=&fields[o->first+i];
    int prev=lookup(o,f->name);
    if(prev>=0) issue("SL-N002",f->name,f->name,"Duplicate binding",NULL,NULL,fields[o->first+prev].name);
    f->active=true; f->mut=mut;
}
static void typed(Op *o,int id,Type t,int ref){
    if(m3) infer3(o,id,t); else infer(o,0,id); expect(id,t,ref);
}
static void run_call(Op *o,Stmt *s){
    Op *c=resolve(s->callee);
    if(!c||!c->kind){error_at("SL-N001",s->callee,"Expected proc or system");return;}
    o->used_fx|=c->fx;
    unsigned missing=c->fx&~o->fx;
    if(missing&FX_WRITE)
        issue("SL-F001",s->callee,s->callee,"Caller lacks required effect","fs.write",NULL,c->name);
    if(missing&FX_READ)
        issue("SL-F001",s->callee,s->callee,"Caller lacks required effect","fs.read",NULL,c->name);
    if(missing&FX_CONSOLE)
        issue("SL-F001",s->callee,s->callee,"Caller lacks required effect","console.write",NULL,c->name);
    Field result=fields[o->first+s->slot];
    if(is(s->key,"try")){
        if(!data[c->out].result||!data[o->out].result||
           data[c->out].arms[0].types[0]!=result.type||
           data[c->out].arms[1].types[0]!=data[o->out].arms[1].types[0])
            error_at("SL-T001",s->key,"try expects matching Result<T,E> types");
    }else if(c->out!=result.type) issue("SL-T001",result.decl,result.decl,"Result mismatch",
        type_name(c->out),type_name(result.type),c->outdecl);
    int n=0;
    bool seen[LOCALS]={0};
    for(int a=s->val;a;a=tree[a].next,n++){
        if(n>=c->params) break;
        Field f=fields[c->first+n];
        typed(o,a,f.type,f.decl);
        if(n<c->inputs) continue;
        Expr e=tree[a];
        int i=lookup(o,e.head);
        if(i<0||e.first!=e.head){error_at("SL-M002",e.head,"Expected live binding");continue;}
        if(n>=c->reads && (seen[i]||!fields[o->first+i].mut))
            error_at("SL-M002",e.head,"Conflicting or immutable edit");
        seen[i]=true;
    }
    int total=0;
    for(int a=s->val;a;a=tree[a].next) total++;
    if(s->split1!=c->inputs||s->split2!=c->reads||total!=c->params)
        error_at("SL-T002",s->callee,"Argument group mismatch");
}
static void statements(Op *o,int id,bool nested){
    Field *base=fields+o->first;
    bool prior[LOCALS];
    for(int i=0;i<o->count;i++) prior[i]=base[i].active;
    for(;id;id=stmts[id].next){
        Stmt *s=stmts+id;
        int k=s->key;
        if(in_words(k,"let var run try")){
            Field f=base[s->slot];
            if(in_words(k,"run try")) run_call(o,s);
            else typed(o,s->val,f.type,f.decl);
            bind(o,s->slot,is(k,"var"));
        }else if(is(k,"set")){
            s->slot=lookup(o,s->other);
            if(s->slot<0) error_at("SL-N001",s->other,"Unknown target");
            else{
                Field f=base[s->slot];
                if(!f.mut) error_at("SL-S003",s->other,"Read-only target");
                typed(o,s->val,f.type,f.decl);
            }
        }else if(is(k,"return")) typed(o,s->val,o->out,o->outdecl);
        else if(is(k,"for")){
            typed(o,s->val,Int,0); typed(o,s->limit,Int,0);
            bind(o,s->slot,false);
            statements(o,s->body,true);
            base[s->slot].active=false;
        }else{
            typed(o,s->val,Bool,0);
            statements(o,s->body,true); statements(o,s->alt,true);
        }
    }
    if(nested) for(int i=0;i<o->count;i++) base[i].active=prior[i];
}
void check_m2(Op *o){
    Field *base=fields+o->first;
    for(int i=0;i<o->count;i++){
        if(base[i].pattern) continue;
        if(i<o->params){
            if(o->kind==System&&i>=o->reads&&!copyable(base[i].type))
                error_at("SL-M002",base[i].name,"system edit requires Copy");
            bind(o,i,i>=o->reads);
        }
        else if(o->kind!=Proc){
            typed(o,base[i].expr,base[i].type,base[i].decl);
            bind(o,i,false);
        }
    }
    if(o->kind==Proc) statements(o,o->body,false);
    if(o->kind!=System){typed(o,o->result,o->out,o->outdecl);return;}
    for(int j=o->body;j;j=stmts[j].next){
        Stmt *s=stmts+j;
        int i=lookup(o,s->key);
        if(i<o->reads||i>=o->params){error_at("SL-S003",s->key,"Not an edit target");continue;}
        if(base[i].expr) error_at("SL-S002",s->key,"Duplicate next target");
        base[i].expr=s->val;
        typed(o,s->val,base[i].type,base[i].decl);
    }
    for(int i=o->reads;i<o->params;i++)
        if(!base[i].expr) error_at("SL-S001",base[i].name,"Missing next target");
}
