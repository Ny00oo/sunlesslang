// Read-only view of the C checker before lowering. Compare the template once,
// independently of how many concrete calls the C back end specializes.
#include "sun.h"
#include "diagnostics.c"
bool m2=true,m3=true;
static void actions(int id){
    for(;id;id=stmts[id].next){
        Stmt s=stmts[id];
        if(s.callee){
            Op *callee=resolve(s.callee);
            int first=s.callee-(qualifier[s.callee]?3:1),j=first,depth=0;
            if(!callee||!is(first,"(")) abort();
            do{
                if(j>=nt) abort();
                depth+=is(j,"(")-is(j,")");
                j++;
            }while(depth);
            printf("T %d %d %s\n",tok[first].a,tok[j-1].b,type_name(callee->out));
        }
        actions(s.body);actions(s.alt);
    }
}
static void facts(Op *o){
    if(file_id[o->name]||o->instance||o->host) return;
    actions(o->body);
    for(int i=0;i<o->count;i++){
        Field f=fields[o->first+i];
        if(f.name&&!is(f.name,"_"))
            printf("B %d %d %s\n",tok[f.name].a,tok[f.name].b,type_name(f.type));
    }
    for(int i=o->first_node;i<=o->last_node;i++){
        Expr e=tree[i];
        if(!e.type) abort();
        printf("T %d %d %s\n",tok[e.first].a,tok[e.last].b,type_name(e.type));
    }
}
int main(int argc,char **argv){
    if(argc!=3||!load(argv[1])) return 2;
    if(*argv[2]) source_root=argv[2];
    load_project(argv[1],false);
    if(errors){
        Issue d=list[0];
        printf("E %s %d %d\n",d.code,tok[d.a].a,tok[d.b].b);
        return 0;
    }
    for(int i=0;i<no;i++) facts(ops+i);
    for(int i=0;i<template_count;i++) facts(templates+i);
    puts("OK");
}
