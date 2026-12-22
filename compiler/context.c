#include "vm.h"
#include "../runtime/diagnostic.h"

// Expose only layouts reachable from this signature, not unrelated source.
static void include_type(Type t,bool *used){
    if(t<FirstUser||t>=(Type)MAXTYPE||used[t]) return;
    used[t]=true;
    Data *d=data+t;
    if(d->element) include_type(d->element,used);
    for(int i=0;i<d->count;i++)
        for(int j=0;j<d->arms[i].count;j++) include_type(d->arms[i].types[j],used);
}
static void layouts(Op o){
    bool used[MAXTYPE]={0};
    include_type(o.out,used);
    for(int i=0;i<o.params;i++) include_type(fields[o.first+i].type,used);
    printf(",\"layouts\":{");
    bool comma=false;
    for(int i=FirstUser;i<ntypes;i++){
        if(!used[i]) continue;
        Data *d=data+i;
        printf("%s\"%s\":{\"kind\":\"%s\",\"copy\":%s",
            comma?",":"",d->name,d->element?"list":d->reader?"reader":d->view?"view":d->binary?"bytes":d->record?"record":"variant",d->copy?"true":"false");
        if(d->element) printf(",\"typeArguments\":[\"%s\"]",type_name(d->element));
        if(d->family){
            int arity=type_templates[d->family-1].formals.arity;
            printf(",\"typeArguments\":[");
            for(int j=0;j<arity;j++) printf("%s\"%s\"",j?",":"",type_name(d->arguments[j]));
            putchar(']');
        }
        printf(",\"arms\":[");
        comma=true;
        for(int j=0;j<d->count;j++){
            Arm *a=d->arms+j;
            printf("%s{\"name\":\"%s\",\"fields\":[",j?",":"",a->name);
            for(int k=0;k<a->count;k++)
                printf("%s{\"name\":\"%s\",\"type\":\"%s\"}",k?",":"",a->field[k],type_name(a->types[k]));
            printf("]}");
        }
        printf("]}");
    }
    putchar('}');
}

int describe(const char *symbol){
    for(int i=0;i<no+template_count;i++){
        bool abstract=i>=no;
        Op o=abstract?templates[i-no]:ops[i];
        char base[NAMECAP];
        if(abstract&&!symbol_name(base,sizeof base,o.name)) continue;
        if(strcmp(symbol,abstract?base:functions[i].name)) continue;
        if(project&&file_id[o.name]&&!o.pub){
            diag_error("CHECK_ERROR","SL-I006","Private operation","Select an exported operation.");
            fputs("SL-I006 private operation\n",stderr);
            return 1;
        }
        printf("{\"profile\":\"%s\",\"snapshotId\":\"%s\",\"name\":",project?"M4.1":extended?"M3":"M2",snapshot);
        token_json(o.name);
        if(abstract){
            printf(",\"typeParameters\":[");
            type_parameters_json(&o);
            printf("],\"instances\":[");
            bool comma=false;
            for(int j=0;j<no;j++) if(ops[j].instance&&ops[j].name==o.name){
                printf("%s\"%s\"",comma?",":"",functions[j].name);comma=true;
            }
            putchar(']');
        }else if(o.instance){
            printf(",\"typeArguments\":[");
            for(int j=0;j<o.arity;j++) printf("%s\"%s\"",j?",":"",type_name(o.types[j]));
            putchar(']');
        }
        if(project) printf(",\"module\":\"%s\"",modules[file_id[o.name]].name);
        printf(",\"kind\":\"%s\",\"public\":%s,\"line\":%d,\"out\":\"%s\",\"params\":[",
               o.kind==Pure?"op":o.kind==System?"system":"proc",o.pub?"true":"false",
               tok[o.name].line,type_name(o.out));
        for(int j=0;j<o.params;j++){
            Field f=fields[o.first+j];
            printf("%s{\"name\":",j?",":"");
            token_json(f.name);
            printf(",\"type\":\"%s\",\"mode\":\"%s\"}",type_name(f.type),
                   j<o.inputs?"in":j<o.reads?"read":"edit");
        }
        printf("],\"fx\":[%s],\"calls\":[",effect_list(o.fx));
        bool seen[OPS]={0},comma=false;
        if(abstract){
            int sites[LIMIT],count=0;
            for(int j=o.first_node;j<=o.last_node;j++){
                Expr *e=tree+j;
                if(e->head==e->first||builtin(e->head)) continue;
                Op *c=resolve(e->head);
                char target[NAMECAP];
                if(!c||!operation_name(target,c->name,e->arity,e->types)) continue;
                bool repeat=false;
                for(int k=0;k<count;k++){
                    Expr *prior=tree+sites[k];
                    if(same(prior->head,e->head)&&symbol_module(prior->head)==symbol_module(e->head)&&
                       prior->arity==e->arity&&!memcmp(prior->types,e->types,sizeof(Type)*e->arity)){
                        repeat=true;break;
                    }
                }
                if(repeat) continue;
                sites[count++]=j;
                if(comma) putchar(',');
                quote(target,(int)strlen(target));comma=true;
            }
        }else for(int p=functions[i].start;p<functions[i].stop;p++){
            if(code[p].code!=CALL) continue;
            int callee=code[p].arg;
            if(seen[callee]) continue;
            if(comma) putchar(',');
            quote(functions[callee].name,(int)strlen(functions[callee].name));
            seen[callee]=true;
            comma=true;
        }
        putchar(']');
        if(extended) layouts(o);
        puts("}");
        return 0;
    }
    diag_error("CHECK_ERROR","SL-N001","Unknown symbol","Check the requested symbol and module.");
    fputs("SL-N001 unknown symbol\n",stderr);
    return 1;
}

void type_parameters_json(const Op *definition){
    for(int j=0;j<definition->arity;j++){
        Data *t=data+definition->types[j];
        printf("%s{\"name\":\"%s\",\"requires\":[",j?",":"",t->name);
        const char *names[]={"Copy","Number","Integer","Equatable"};
        bool comma=false;
        for(int k=0;k<4;k++) if(t->rules&(1u<<k)){
            printf("%s\"%s\"",comma?",":"",names[k]);comma=true;
        }
        printf("]}");
    }
}
