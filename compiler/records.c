#include "sun.h"

TypeTemplate type_templates[MAXTYPE];
int type_template_count;

// A one-based family identifies the original declaration, independent of aliases.
int find_type_template(int token){
    int module=symbol_module(token);
    for(int i=0;i<type_template_count;i++){
        int name=type_templates[i].formals.name;
        if(file_id[name]==module&&same(name,token)) return i+1;
    }
    return 0;
}

Type type_instance(int family,Expr *use){
    TypeTemplate *r=type_templates+family-1;
    Op *def=&r->formals;
    if(!valid_arguments(def,use)) return Bad;
    bool symbolic=false,exported=def->pub;
    for(int i=0;i<use->arity;i++){
        if(use->types[i]>=(Type)MAXTYPE) symbolic=true;
        if(!public_type(use->types[i])) exported=false;
    }
    int *end=symbolic?&symbol_end:&ntypes;
    size_t bytes=sizeof(Type)*use->arity;
    for(int i=symbolic?MAXTYPE:FirstUser;i<*end;i++){
        if(data[i].family==family&&!memcmp(use->types,data[i].arguments,bytes)) return (Type)i;
    }
    char full[NAMECAP];
    if(!operation_name(full,def->name,use->arity,use->types)||strlen(full)>=LABEL){
        error_at("SL-V001",use->head,"Type specialization name too long");
        return Bad;
    }
    // Materialize inner layouts first so every serialized field points backwards.
    Data layout=r->layout;
    int depth=1;
    for(int i=0;i<use->arity;i++){
        int nested=data[use->types[i]].depth;
        if(nested>=depth) depth=nested+1;
    }
    unsigned rules=COPY|EQUATABLE;
    for(int i=0;i<layout.count;i++){
        Arm *a=layout.arms+i;
        for(int j=0;j<a->count;j++){
            Type t=substitute(a->types[j],def,use);
            if(!t) return Bad;
            a->types[j]=t;
            rules&=capabilities(t);
            if(data[t].depth>=depth) depth=data[t].depth+1;
        }
    }
    if(depth>16||*end>=(symbolic?SYMBOL_END:MAXTYPE)){
        error_at("SL-V001",use->head,"Type layout limit");
        return Bad;
    }
    Data *d=data+*end;
    *d=layout;
    d->family=family;
    memcpy(d->arguments,use->types,bytes);
    strcpy(d->name,full);
    d->depth=depth;
    d->copy=(rules&COPY)!=0;d->rules=rules;d->exported=exported;
    return (Type)(*end)++;
}

static void fields_json(const Arm *a){
    for(int k=0;k<a->count;k++)
        printf("%s{\"name\":\"%s\",\"type\":\"%s\"}",k?",":"",a->field[k],type_name(a->types[k]));
}
void type_graph_json(bool record){
    bool started=false;
    for(int i=0;i<type_template_count;i++){
        TypeTemplate *r=type_templates+i;
        if(r->layout.record!=record) continue;
        if(!started) printf("],\"%sTemplates\":[",record?"record":"variant");
        Op *def=&r->formals;
        int n=def->name;
        printf("%s{\"module\":\"%s\",\"name\":",started?",":"",modules[file_id[n]].name);
        token_json(n);
        printf(",\"public\":%s,\"typeParameters\":[",def->pub?"true":"false");
        type_parameters_json(def);
        started=true;
        if(record){
            printf("],\"fields\":[");
            fields_json(r->layout.arms);
        }else{
            printf("],\"arms\":[");
            for(int j=0;j<r->layout.count;j++){
                Arm *a=r->layout.arms+j;
                printf("%s{\"name\":\"%s\",\"fields\":[",j?",":"",a->name);
                fields_json(a);
                printf("]}");
            }
        }
        printf("],\"instances\":[");
        bool comma=false;
        for(int t=FirstUser;t<ntypes;t++) if(data[t].family==i+1){
            printf("%s{\"name\":\"%s\",\"copy\":%s}",comma?",":"",data[t].name,data[t].copy?"true":"false");
            comma=true;
        }
        printf("]}");
    }
}
