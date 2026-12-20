#include "sun.h"
#include <math.h>
#include <errno.h>
#include <stdint.h>
bool label(int token,char *dest){
    int n=tok[token].b-tok[token].a;
    if(n>=LABEL) return false;
    memcpy(dest,src+tok[token].a,(size_t)n);dest[n]=0;
    return true;
}
Type named(int token){
    int id=symbol_module(token);
    for(int t=FirstUser;t<ntypes;t++){
        int n=type_token[t];
        if(n&&file_id[n]==id&&same(n,token)) return (Type)t;
    }
    return Bad;
}
int arm_index(Type t,int token){
    for(int i=0;i<data[t].count;i++) if(is(token,data[t].arms[i].name)) return i;
    return -1;
}
Type list_type(Type item){
    if(!item||data[item].view||!strcmp(data[item].name,"Option<ByteView>")||data[item].depth>=16) return Bad;
    bool symbolic=item>=(Type)MAXTYPE;
    int *end=symbolic?&symbol_end:&ntypes;
    for(int i=symbolic?MAXTYPE:FirstUser;i<*end;i++)
        if(data[i].element==item) return (Type)i;
    if(*end>=(symbolic?SYMBOL_END:MAXTYPE)) return Bad;
    char name[LABEL];
    int n=snprintf(name,sizeof name,"List<%s>",type_name(item));
    if(n<0||n>=LABEL) return Bad;
    Data *d=data+*end;
    strcpy(d->name,name);
    d->element=item;
    d->depth=data[item].depth+1;
    return (Type)(*end)++;
}

Type generic(bool result,Type a,Type b){
    char name[LABEL];
    int n=result?snprintf(name,LABEL,"Result<%s,%s>",type_name(a),type_name(b)):
                 snprintf(name,LABEL,"Option<%s>",type_name(a));
    if(n>=LABEL) return Bad;
    bool symbolic=a>=(Type)MAXTYPE||b>=(Type)MAXTYPE;
    int *end=symbolic?&symbol_end:&ntypes;
    for(int i=symbolic?MAXTYPE:FirstUser;i<*end;i++){
        Data *old=data+i;
        if(!strcmp(old->name,name)&&old->arms[0].types[0]==a&&old->arms[1].types[0]==b)
            return (Type)i;
    }
    if(*end>=(symbolic?SYMBOL_END:MAXTYPE)) return Bad;
    Data *d=&data[*end];
    d->depth=1+(data[a].depth>data[b].depth?data[a].depth:data[b].depth);
    if(d->depth>16) return Bad;
    strcpy(d->name,name);d->result=result;d->count=2;d->copy=copyable(a)&&copyable(b);
    strcpy(d->arms[0].name,result?"Ok":"Some");
    strcpy(d->arms[1].name,result?"Err":"None");
    d->arms[0].types[0]=a; d->arms[0].count=1;
    d->arms[1].types[0]=b; d->arms[1].count=result;
    return (Type)(*end)++;
}

static Type child(Op *o,int id,Type want,int ref){
    Type t=infer3(o,id,want);
    expect(id,want,ref);
    return t;
}
static Type broken(int h,const char *msg){
    error_at("SL-T001",h,msg);
    return Bad;
}
static Type record_expr(Op *o,Expr *e){
    int h=e->head,a=e->child;
    Type t=e->hint;
    if(!is(h,"make")){
        t=infer3(o,a,Bad);
        a=tree[a].next;
    }
    if(!data[t].record) return broken(h,"Expected record");
    Arm *r=data[t].arms;
    bool seen[MEMBERS]={0};
    if(is(h,"get")){
        for(int j=0;j<r->count;j++) if(is(e->label,r->field[j])){
            e->slot=j;
            if(!copyable(r->types[j])) return broken(h,"Cannot extract non-Copy field");
            return r->types[j];
        }
        return broken(e->label,"Unknown field");
    }
    if(is(h,"with")&&!a) return broken(h,"Missing field change");
    for(;a;a=tree[a].next){
        int n=tree[a].aux,j=0;
        while(j<r->count&&!is(n,r->field[j])) j++;
        if(j==r->count||seen[j]) return broken(n,"Unknown or repeated field");
        seen[j]=true;
        child(o,a,r->types[j],0);
        tree[a].aux=j;
    }
    if(is(h,"make")) for(int j=0;j<r->count;j++) if(!seen[j]) return broken(h,"Missing record field");
    return t;
}
static Type match_expr(Op *o,Expr *e,Type want){
    Type t=infer3(o,e->child,Bad),out=Bad;
    if(t<FirstUser||data[t].parameter||data[t].record||data[t].element||data[t].binary||data[t].view||data[t].reader) return broken(e->head,"Expected variant");
    bool seen[MEMBERS]={0};
    for(int j=e->arm;j;j=branches[j].next){
        Branch *b=branches+j;
        int k=b->index=arm_index(t,b->name);
        if(k<0||seen[k]) return broken(b->name,"Unknown or repeated branch");
        seen[k]=true;
        Arm *arm=data[t].arms+k;
        if(b->count!=arm->count) return broken(b->name,"Wrong pattern arity");
        Field *f=fields+o->first+b->first;
        for(int n=0;n<b->count;n++){
            f[n].type=arm->types[n];
            if(is(f[n].name,"_")) continue;
            if(lookup(o,f[n].name)>=0) error_at("SL-N002",f[n].name,"Duplicate pattern name");
            f[n].active=true;
        }
        Type body=child(o,b->body,out?out:want,0);
        if(!out) out=body;
        for(int n=0;n<b->count;n++) f[n].active=false;
    }
    for(int i=0;i<data[t].count;i++) if(!seen[i]){
        error_at("SL-T003",e->head,"Non-exhaustive match");return Bad;
    }
    return out;
}
static Type infer_form(Op *o,Expr *e,Type want){
    int h=e->head,a=e->child;
    if(h==e->first){
        if(tok[h].kind==Num){
            const char *p=src+tok[h].a;
            errno=0;
            if(want==U64){
                (void)strtoull(p,NULL,10);
                if(errno||*p=='-') return broken(h,"Integer outside U64");
                return U64;
            }
            long long x=strtoll(p,NULL,10);
            if(errno||x<INT32_MIN||x>INT32_MAX) return broken(h,"Integer outside I32");
            return Int;
        }
        if(tok[h].kind==String) return Text;
        if(tok[h].kind==Decimal){
            Type t=want==Double?Double:Real;
            double v=t==Real?strtof(src+tok[h].a,NULL):strtod(src+tok[h].a,NULL);
            if(!isfinite(v)) return broken(h,"Floating literal out of range");
            return t;
        }
        if(in_words(h,"true false")) return Bool;
        if(is(h,"unit")) return Unit;
        e->slot=lookup(o,h);
        if(e->slot<0){error_at("SL-N001",h,"Unknown binding");return Bad;}
        return fields[o->first+e->slot].type;
    }
    if(in_words(h,"get make with")) return record_expr(o,e);
    if(is(h,"match")) return match_expr(o,e,want);
    if(is(h,"tag")){
        int k=e->slot=arm_index(e->hint,e->label);
        if(k<0||data[e->hint].record) return broken(h,"Invalid variant tag");
        Arm *r=data[e->hint].arms+k;
        for(int j=0;j<r->count;j++){
            if(!a) return broken(h,"Missing payload");
            child(o,a,r->types[j],0); a=tree[a].next;
        }
        if(a) return broken(h,"Extra payload");
        return e->hint;
    }
    Op *c=builtin(h)?NULL:resolve(h);
    if(!c&&!builtin(h)){error_at("SL-N001",h,"Unknown operation");return Bad;}
    if(c&&(c->arity||e->arity)){
        c=bind_call(o,c,e);
        if(!c) return Bad;
    }
    if(c&&c->kind){error_at("SL-F001",h,"Use run");return Bad;}
    int n=0;
    for(int j=a;j;j=tree[j].next) n++;
    if(is(h,"list")) return n?broken(h,"Expected empty list constructor"):e->hint;
    if(in_words(h,"append length at toBytes")){
        if(n!=(in_words(h,"append at")?2:1)){
            error_at("SL-T002",h,"Wrong argument count");return Bad;
        }
        Type t=infer3(o,a,Bad),item=data[t].element;
        if(!item) return broken(h,"Expected List<T>");
        if(is(h,"length")) return U64;
        if(is(h,"append")){
            child(o,tree[a].next,item,0);
            return t;
        }
        if(is(h,"at")){
            if(!copyable(item)) return broken(h,"at requires a Copy element");
            child(o,tree[a].next,U64,0);
        }else{
            if(item!=U64) return broken(h,"Expected List<U64>");
            item=bytes_type();
        }
        Type option=item?generic(false,item,Bad):Bad;
        if(!option) error_at("SL-V001",h,"Type limit");
        return option;
    }
    int count=c?c->reads:is(h,"if")?3:in_words(h,"neg not byteLength take")?1:2;
    if(n!=count){error_at("SL-T002",h,"Wrong argument count");return Bad;}
    if(c){
        for(int i=0;i<count;i++,a=tree[a].next){
            Field f=fields[c->first+i];
            child(o,a,substitute(f.type,c,e),f.decl);
            if(i>=c->inputs&&(tree[a].head!=tree[a].first||lookup(o,tree[a].head)<0))
                error_at("SL-M002",tree[a].head,"read needs a binding");
        }
        return substitute(c->out,c,e);
    }
    int b=tree[a].next;
    if(is(h,"take")){
        if(tree[a].first!=tree[a].head||lookup(o,tree[a].head)<0) return broken(h,"take requires a binding");
        return infer3(o,a,Bad);
    }
    if(is(h,"byteLength")){
        Type input=infer3(o,a,Bad);
        if(input!=Text&&!data[input].binary&&!data[input].view) return broken(h,"Expected Text, Bytes or ByteView");
        return U64;
    }
    if(is(h,"if")){
        child(o,a,Bool,0);
        Type t=infer3(o,b,want);child(o,tree[b].next,t,0);return t;
    }
    if(in_words(h,"and or not")){
        child(o,a,Bool,0);if(b) child(o,b,Bool,0);return Bool;
    }
    bool compare=in_words(h,"eq ne lt le gt ge");
    Type hint=compare?Bad:want;
    if(b&&(tok[tree[a].head].kind==Decimal||tok[tree[a].head].kind==Num)&&tok[tree[b].head].kind!=tok[tree[a].head].kind){
        Type right=infer3(o,b,hint); hint=right;
    }
    Type t=infer3(o,a,hint);
    if(b) child(o,b,t,0);
    if(t>=(Type)MAXTYPE){
        unsigned want=in_words(h,"eq ne")?EQUATABLE:is(h,"rem")?INTEGER:NUMBER;
        if(!(capabilities(t)&want)||is(h,"neg")){
            error_at("SL-G003",h,"Operation not guaranteed by declared constraints");
            return Bad;
        }
        return compare?Bool:t;
    }
    if(!in_words(h,"eq ne")&&t!=Int&&t!=U64&&!floating(t)) return broken(h,"Expected number");
    if(is(h,"neg")&&t==U64) return broken(h,"Unsigned negation");
    if(is(h,"rem")&&t!=Int&&t!=U64) return broken(h,"Integer remainder only");
    return compare?Bool:t;
}
Type infer3(Op *o,int id,Type want){
    Expr *e=tree+id;
    if(e->type) return e->type;
    return e->type=infer_form(o,e,want);
}
