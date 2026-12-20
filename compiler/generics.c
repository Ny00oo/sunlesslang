#include "sun.h"

// Symbolic types stay outside the serializable VM type table.
Op templates[OPS];
int template_count,symbol_end=MAXTYPE;

Type parameter_type(int token,unsigned rules){
    if(symbol_end==SYMBOL_END) return Bad;
    Type t=(Type)symbol_end++;
    Data *d=data+t;
    d->parameter=token;
    d->rules=rules;
    d->copy=(rules&COPY)!=0;
    if(!label(token,d->name)) return Bad;
    return t;
}
unsigned capabilities(Type t){
    if(data[t].parameter) return data[t].rules;
    if(t==Int||t==U64) return INTEGER|NUMBER|COPY|EQUATABLE;
    if(floating(t)) return NUMBER|COPY|EQUATABLE;
    unsigned bits=copyable(t)?COPY:0;
    if(data[t].element) return capabilities(data[t].element)&EQUATABLE;
    if(data[t].family) return data[t].rules;
    if(t>=(Type)MAXTYPE){
        Data *d=data+t;
        for(int i=0;i<d->count;i++) for(int j=0;j<d->arms[i].count;j++)
            if(!(capabilities(d->arms[i].types[j])&EQUATABLE)) return bits;
    }
    return bits|EQUATABLE;
}
Type substitute(Type t,Op *def,Expr *call){
    if(t<(Type)MAXTYPE) return t;
    for(int i=0;i<def->arity;i++) if(t==def->types[i]) return call->types[i];
    Data *d=data+t;
    if(d->parameter) return t;
    if(d->element){
        Type list=list_type(substitute(d->element,def,call));
        if(!list) error_at("SL-V001",call->head,"List type limit");
        return list;
    }
    if(d->family){
        Expr use={.head=call->head,.arity=type_templates[d->family-1].formals.arity};
        for(int i=0;i<use.arity;i++){
            use.type_at[i]=call->head;
            use.types[i]=substitute(d->arguments[i],def,call);
            if(!use.types[i]) return Bad;
        }
        return type_instance(d->family,&use);
    }
    Type a=substitute(d->arms[0].types[0],def,call);
    Type b=d->result?substitute(d->arms[1].types[0],def,call):Bad;
    if(!a||(d->result&&!b)) return Bad;
    Type result=generic(d->result,a,b);
    if(!result) error_at("SL-V001",call->head,"Generic type limit");
    return result;
}
bool valid_arguments(Op *def,Expr *call){
    int h=call->head;
    if(call->arity!=def->arity){
        char expected[16],actual[16];
        snprintf(expected,sizeof expected,"%d",def->arity);
        snprintf(actual,sizeof actual,"%d",call->arity);
        issue("SL-G001",h,h,"Wrong type argument count",expected,actual,def->name);
        return false;
    }
    for(int i=0;i<def->arity;i++){
        Data *formal=data+def->types[i];
        unsigned missing=formal->rules&~capabilities(call->types[i]);
        if(missing){
            const char *want=missing&INTEGER?"Integer":missing&NUMBER?"Number":missing&COPY?"Copy":"Equatable";
            int at=call->type_at[i];
            issue("SL-G002",at,at,"Unsatisfied constraint",want,type_name(call->types[i]),formal->parameter);
            return false;
        }
    }
    return true;
}
Op *bind_call(Op *caller,Op *def,Expr *call){
    int h=call->head;
    if(!valid_arguments(def,call)) return NULL;
    if(!def->arity) return def;
    if(caller->arity&&!caller->instance) return def;
    for(int i=0;i<no;i++){
        Op *o=ops+i;
        if(o->instance&&o->name==def->name&&!memcmp(call->types,o->types,sizeof(Type)*def->arity)){
            call->target=i;
            return o;
        }
    }
    if(no+template_count>=OPS){
        error_at("SL-V001",h,"Specialization limit");
        return NULL;
    }
    char full[NAMECAP];
    if(!operation_name(full,def->name,call->arity,call->types)){
        error_at("SL-V001",h,"Specialization name too long");
        return NULL;
    }
    call->target=no;
    return instantiate(def,call->types);
}

bool operation_name(char *buf,int token,int arity,const Type *args){
    if(!symbol_name(buf,NAMECAP,token)) return false;
    size_t used=strlen(buf);
    for(int j=0;j<arity;j++){
        int n=snprintf(buf+used,NAMECAP-used,"%c%s",j?',':'<',type_name(args[j]));
        if(n<0||(size_t)n+2>NAMECAP-used) return false;
        used+=(size_t)n;
    }
    if(arity) strcpy(buf+used,">");
    return true;
}
