#include "sun.h"
Op *resolve(int name){
    int id=symbol_module(name);
    for(int i=0;i<no;i++) if(!ops[i].instance&&file_id[ops[i].name]==id&&same(name,ops[i].name)) return &ops[i];
    for(int i=0;i<template_count;i++)
        if(file_id[templates[i].name]==id&&same(name,templates[i].name)) return &templates[i];
    return NULL;
}
void analyze(void){
    for(int i=0;i<template_count&&!errors;i++){
        Op *o=templates+i,*prior=resolve(o->name);
        if(prior!=o) issue("SL-N002",o->name,o->name,"Duplicate op",NULL,NULL,prior->name);
        check_m2(o);
        if(!errors) ownership(o);
    }
    if(template_count&&errors) return;
    for(int i=0;i<no && errors<ERRORS;i++){
        Op *o=ops+i;
        Op *prior=resolve(o->name);
        if(!o->instance&&prior!=o) issue("SL-N002",o->name,o->name,"Duplicate op",NULL,NULL,prior->name);
        if(o->host) continue;
        if(m2){check_m2(o);if(m3&&!errors) ownership(o);continue;}
        for(int j=0;j<o->count;j++){
            int n=fields[o->first+j].name;
            for(int k=0;k<j;k++){
                int prev=fields[o->first+k].name;
                if(same(n,prev)){
                    issue("SL-N002",n,n,"Duplicate binding",NULL,NULL,prev);
                    break;
                }
            }
        }
        check_op(o);
    }
}
