#include "sun.h"
#include <setjmp.h>
#include <stdint.h>
#include <errno.h>
Expr tree[LIMIT+2];
Field fields[LIMIT+2];
Op ops[OPS];
int no;
static int pos=1,nodes,nf;
static jmp_buf recovery;
static Op *active,*replay;
static Type *arguments;

static _Noreturn void fail(const char *code,const char *what){
    error_at(code,pos,what);
    longjmp(recovery,1);
}
static bool accept(const char *s){
    if(!is(pos,s)) return false;
    ++pos; return true;
}
static void need(const char *s,int open){
    if(accept(s)) return;
    if(in_words(pos,"types requires")||is(pos,"<")) fail("SL-V001","Generics not supported in this profile");
    issue("SL-P001",pos,pos,"Expected token",s,NULL,open);
    longjmp(recovery,1);
}
static int name(void){
    if(tok[pos].kind!=Word) fail("SL-P001","Expected name");
    if(protected_name(pos)) fail("SL-N002","Reserved name");
    return pos++;
}
// Dependency modules precede their users in the parser's traversal.
static int member(int alias,bool operation){
    need(".",0);
    int target=name();
    if(imported(alias)<0){
        error_at("SL-I005",alias,"Unknown import alias");
        longjmp(recovery,1);
    }
    qualifier[target]=alias;
    if(operation){
        Op *o=resolve(target);
        if(!o||!o->pub){
            issue(o?"SL-I006":"SL-N001",target,target,o?"Private operation":"Unknown imported operation",
                  NULL,NULL,o?o->name:0);
            longjmp(recovery,1);
        }
    }
    return target;
}
Branch branches[LIMIT+2];
static int nb,defining,view_parameter;
static void type_parameters(Op *o);
static Type parse_type(int depth){
    if(depth>16) fail("SL-V001","Type nesting limit");
    if(active) for(int i=0;i<active->arity;i++){
        Type formal=replay?replay->types[i]:active->types[i];
        if(same(data[formal].parameter,pos)&&!is(pos+1,".")){
            pos++;
            return active->types[i];
        }
    }
    if(accept("I32")) return Int;
    if(m2&&accept("Unit")) return Unit;
    if(accept("Bool")) return Bool;
    if(m3){
        extended=true;
        if(project&&is(pos,"ByteView")){
            if(pos!=view_parameter&&strcmp(modules[file_id[pos]].name,"std.view"))
                fail("SL-M004","ByteView is restricted to read parameters and match bindings");
            pos++;
            Type t=view_type();
            if(!t) fail("SL-V001","Type limit");
            return t;
        }
        if(project&&accept("FileReader")){
            Type t=reader_type();
            if(!t) fail("SL-V001","Type limit");
            return t;
        }
        if(project&&accept("Bytes")){
            Type t=bytes_type();
            if(!t) fail("SL-V001","Type limit");
            return t;
        }
        if(project&&accept("IoError")){
            Type t=io_error_type();
            if(!t) fail("SL-V001","Type limit");
            return t;
        }
        if(accept("F32")) return Real;
        if(accept("F64")) return Double;
        if(accept("Text")) return Text;
        if(accept("U64")) return U64;
        if(accept("List")){
            need("<",0);
            Type item=parse_type(depth+1);
            need(">",0);
            Type t=list_type(item);
            if(!t) fail("SL-V001","Unsupported list element or type limit");
            return t;
        }
        if(in_words(pos,"Option Result")){
            bool result=is(pos++,"Result");
            need("<",0);
            Type a=parse_type(depth+1),b=Bad;
            if(result){need(",",0); b=parse_type(depth+1);}
            need(">",0);
            Type t=generic(result,a,b);
            if(!t) fail("SL-V001","Type limit");
            return t;
        }
        bool imported_type=project&&tok[pos].kind==Word&&is(pos+1,".");
        int ref=pos;
        if(imported_type){
            int alias=name();
            ref=member(alias,false);
        }else if(defining&&same(defining,pos)){
            issue("SL-G004",pos,pos,"Recursive type has no finite layout",NULL,NULL,defining);
            longjmp(recovery,1);
        }
        Type t=named(ref);
        int family=find_type_template(ref);
        Op *def=family?&type_templates[family-1].formals:NULL;
        if(imported_type&&!(def?def->pub:t&&type_public[t])){
            bool hidden=def||t;
            issue(hidden?"SL-I006":"SL-N001",ref,ref,hidden?"Private type":"Unknown imported type",
                  NULL,NULL,def?def->name:type_token[t]);
            longjmp(recovery,1);
        }
        if(t||def){
            if(!imported_type) pos++;
            if(!def){
                if(is(pos,"<")) fail("SL-G001","Type does not accept arguments");
                return t;
            }
            Expr use={.head=ref};
            if(accept("<")){
                if(is(pos,">")) fail("SL-G001","Empty type argument list");
                do{
                    if(use.arity==TYPE_ARGS) fail("SL-V001","Type argument limit");
                    use.type_at[use.arity]=pos;
                    use.types[use.arity++]=parse_type(depth+1);
                }while(accept(","));
                need(">",ref);
            }
            Type instance=type_instance(family,&use);
            if(!instance) longjmp(recovery,1);
            return instance;
        }
    }
    if(tok[pos].kind==Word && !is(pos,"op")) fail("SL-V001","Unknown or unsupported type");
    fail("SL-P001","Expected type");
}
static Type type(void){return parse_type(1);}
static void members(Arm *a,Data *d){
    need("[",0);
    while(!accept("]")){
        int n=name(),i=a->count;
        if(i==MEMBERS||!label(n,a->field[i])) fail("SL-V001","Field limit");
        for(int j=0;j<i;j++) if(is(n,a->field[j])) fail("SL-N002","Duplicate field");
        need(":",0);
        Type t=a->types[i]=type();
        d->copy=d->copy&&copyable(t);
        if(t>=FirstUser&&data[t].depth>=d->depth) d->depth=data[t].depth+1;
        a->count++;
    }
}
static void datatype(bool pub){
    extended=true;
    Data d={.record=is(pos,"record"),.copy=true,.depth=1};
    pos++;
    int n=name();
    if(named(n)||find_type_template(n)) fail("SL-N002","Duplicate type");
    defining=n;
    if(project&&accept("types")){
        if(type_template_count>=MAXTYPE) fail("SL-V001","Type template limit");
        TypeTemplate *r=type_templates+type_template_count;
        *r=(TypeTemplate){.formals={.name=n,.pub=pub}};
        type_parameters(&r->formals);
        active=&r->formals;
    }
    if(!symbol_name(d.name,LABEL,n)) fail("SL-V001","Type name too long");
    if(d.record){d.count=1;members(&d.arms[0],&d);}
    else{
        need("[",0);
        while(!accept("]")){
            int a=name();
            if(d.count==MEMBERS||!label(a,d.arms[d.count].name)) fail("SL-V001","Variant limit");
            for(int i=0;i<d.count;i++) if(is(a,d.arms[i].name)) fail("SL-N002","Duplicate variant");
            members(&d.arms[d.count++],&d);
        }
        if(!d.count) fail("SL-P001","Empty variant");
    }
    need("end",n);
    if(ntypes>=MAXTYPE||d.depth>16) fail("SL-V001","Type limit");
    if(project&&pub) for(int j=0;j<d.count;j++)
        for(int k=0;k<d.arms[j].count;k++) if(!public_type(d.arms[j].types[k]))
            error_at("SL-I009",n,"Public type exposes a private field type");
    defining=0;
    if(active){
        type_templates[type_template_count++].layout=d;
        active=NULL;
        return;
    }
    type_token[ntypes]=n;
    type_public[ntypes]=pub;
    data[ntypes++]=d;
}
static int expr(int depth){
    if(depth>DEPTH) fail("SL-V001","Expression depth exceeded");
    if(nodes>=LIMIT) fail("SL-V001","Expression limit after specialization");
    int id=++nodes;
    Expr *e=&tree[id];
    e->first=pos;
    if(accept("(")){
        if(tok[pos].kind!=Word) fail("SL-P001","Expected operation");
        if(protected_name(pos)&&!builtin(pos)) fail("SL-V001","Operation not supported in this profile");
        e->head=pos++;
        if(project&&is(pos,".")) e->head=member(e->head,true);
        if(m3&&is(e->head,"list")){
            extended=true;
            need("<",e->head);
            e->hint=list_type(type());
            if(!e->hint) fail("SL-V001","Unsupported list element or type limit");
            need(">",e->head);
        }else if(project&&accept("<")){
            if(is(pos,">")) fail("SL-G001","Empty type argument list");
            if(builtin(e->head)) fail("SL-G001","Builtin does not accept type arguments");
            do{
                if(e->arity==TYPE_ARGS) fail("SL-V001","Type argument limit");
                e->type_at[e->arity]=pos;
                e->types[e->arity++]=type();
            }while(accept(","));
            need(">",e->head);
        }
        int *link=&e->child;
        if(m3 && in_words(e->head,"make with get tag match take byteLength")){
            extended=true;
            if(is(e->head,"tag")){
                e->hint=type(); e->label=name();
            }else if(is(e->head,"match")){
                e->child=expr(depth+1);
                int *tail=&e->arm;
                while(accept("[")){
                    if(nb>=LIMIT) fail("SL-V001","Branch limit after specialization");
                    *tail=++nb;
                    Branch *b=branches+nb; tail=&b->next;
                    b->name=name(); need("[",0);
                    b->first=pos;
                    while(!accept("]")){
                        if(!accept("_")) name();
                        b->count++;
                    }
                    b->body=expr(depth+1);
                    need("]",0);
                }
                need(")",e->first); e->last=pos-1; return id;
            }else if(is(e->head,"get")){
                e->child=expr(depth+1); e->label=name();
                need(")",e->first);e->last=pos-1;return id;
            }else if(in_words(e->head,"make with")){
                if(is(e->head,"make")) e->hint=type();
                else{*link=expr(depth+1);link=&tree[*link].next;}
                need("[",0);
                while(!accept("]")){
                    int n=name();need(":=",0);
                    *link=expr(depth+1);
                    tree[*link].aux=n;
                    link=&tree[*link].next;
                }
                need(")",e->first);e->last=pos-1;return id;
            }
        }
        while(!is(pos,")")){
            if(pos==nt||in_words(pos,"end op pub give let")||is(pos,"]")) need(")",e->first);
            *link=expr(depth+1);
            link=&tree[*link].next;
        }
        pos++;
    }else{
        e->head=pos;
        if(tok[pos].kind==Decimal||tok[pos].kind==String) pos++;
        else if(tok[pos].kind==Num){
            errno=0;
            long long x=strtoll(src+tok[pos].a,NULL,10);
            if(!m3&&(errno||x<INT32_MIN||x>INT32_MAX))
                error_at("SL-T001",pos,"Integer outside I32");
            pos++;
        }else if(!(m2&&accept("unit"))&&!accept("true")&&!accept("false")){
            if(is(pos,"unit")) fail("SL-V001","Unit not supported in this profile");
            name();
        }
    }
    e->last=pos-1;
    return id;
}
static void field(Op *o,bool local,bool read_param){
    if(o->count==LOCALS) fail("SL-V001","Too many bindings");
    if(nf>=LIMIT) fail("SL-V001","Field limit after specialization");
    Field *f=&fields[nf++];
    f->name=name();
    need(":",0);
    view_parameter=read_param?pos:0;
    f->decl=pos; f->type=type();
    view_parameter=0;
    if(local){need(":=",0); f->expr=expr(1);}
    o->count++;
}
static void empty_list(const char *label){
    need(label,0);
    int open=pos;
    need("[",0);
    if(tok[pos].kind==Word && !protected_name(pos)) fail("SL-V001","Nonempty list not supported in this profile");
    need("]",open);
}
Stmt stmts[LIMIT+2];
static int ns;
static void parameters(Op *o,const char *label){
    need(label,0);
    int open=pos;
    need("[",0);
    while(!is(pos,"]")){
        if(tok[pos].kind!=Word||in_words(pos,"read edit fx op pub end")) need("]",open);
        field(o,false,!strcmp(label,"read"));
    }
    pos++;
}
static int block(Op *o,int depth){
    if(depth>DEPTH) fail("SL-V001","Block depth exceeded");
    int first=0,*tail=&first;
    while(pos<nt&&!in_words(pos,"end else give")){
        if(in_words(pos,"proc system op pub")) fail("SL-P001","Unclosed proc");
        *tail=++ns;
        Stmt *s=&stmts[ns];
        tail=&s->next;
        int k=s->key=pos++;
        if(in_words(k,"let var run")||(m3&&is(k,"try"))){
            s->slot=o->count;
            field(o,false,false);
            need(":=",0);
            if(is(k,"try")) extended=true;
            if(!in_words(k,"run try")) s->val=expr(1);
            else{
                need("(",0); s->callee=name();
                if(project&&is(pos,".")) s->callee=member(s->callee,true);
                int *link=&s->val,n=0;
                for(int list=0;list<3;list++){
                    need("[",0);
                    while(!accept("]")){
                        *link=expr(1);
                        link=&tree[*link].next;
                        n++;
                    }
                    if(!list) s->split1=n;
                    if(list==1) s->split2=n;
                }
                need(")",0);
            }
        }
        else if(is(k,"set")){
            s->other=name(); need(":=",0); s->val=expr(1);
        }else if(is(k,"return")) s->val=expr(1);
        else if(in_words(k,"when while for")){
            if(is(k,"for")){
                if(o->count+2>LOCALS) fail("SL-V001","Too many bindings");
                s->slot=o->count;
                int index=name();
                fields[nf++]=(Field){.name=index,.type=Int,.decl=index};
                fields[nf++]=(Field){.type=Int};
                o->count+=2;
                need("from",0); s->val=expr(1);
                need("until",0); s->limit=expr(1);
            }else s->val=expr(1);
            need("do",0);
            s->body=block(o,depth+1);
            if(is(k,"when")&&accept("else")) s->alt=block(o,depth+1);
            need("end",k);
        }else fail("SL-P001","Expected statement");
    }
    return first;
}
static void type_parameters(Op *o){
    need("[",0);
    if(is(pos,"]")) fail("SL-G001","Expected at least one type parameter");
    while(!accept("]")){
        if(o->arity==TYPE_ARGS) fail("SL-V001","Type parameter limit");
        if(named(pos)||find_type_template(pos)||(defining&&same(pos,defining))) fail("SL-G003","Type parameter shadows a declared type");
        for(int i=0;i<o->arity;i++)
            if(same(pos,data[o->types[i]].parameter)) fail("SL-G003","Repeated type parameter");
        int token=name();
        unsigned rules=0;
        if(accept("requires")){
            need("[",0);
            if(is(pos,"]")) fail("SL-G003","Empty constraint list");
            while(!accept("]")){
                unsigned bit=is(pos,"Copy")?COPY:is(pos,"Number")?NUMBER:
                             is(pos,"Integer")?INTEGER:is(pos,"Equatable")?EQUATABLE:0;
                if(!bit||(bit&rules)) fail("SL-G003","Unsupported or duplicate constraint");
                rules|=bit;pos++;
            }
        }
        if(rules&INTEGER) rules|=NUMBER;
        if(rules&NUMBER) rules|=COPY|EQUATABLE;
        Type t=parameter_type(token,rules);
        if(!t) fail("SL-V001","Symbolic type limit");
        o->types[o->arity++]=t;
    }
    o->body_token=pos;
}
static void declaration(void){
    active=NULL;defining=0;
    Op op={.first=nf,.start=pos,.first_node=nodes+1};
    int before=nb;
    op.pub=accept("pub");
    if(m3&&in_words(pos,"record variant")){datatype(op.pub);return;}
    if(m2&&accept("system")) op.kind=System;
    else if(m2&&accept("proc")) op.kind=Proc;
    else{
        if(in_words(pos,"use record variant system proc const async")) fail("SL-V001","Unsupported declaration");
        need("op",0);
    }
    op.name=name();
    if(project&&accept("types")){
        if(op.kind!=Pure) fail("SL-G003","Only op supports type parameters");
        if(replay){
            op.arity=replay->arity;op.instance=true;
            memcpy(op.types,arguments,sizeof(Type)*op.arity);
            pos=replay->body_token;
        }else type_parameters(&op);
        active=&op;
    }
    parameters(&op,"in"); op.inputs=op.count;
    if(m2) parameters(&op,"read"); else empty_list("read");
    op.reads=op.count;
    if(op.kind) parameters(&op,"edit"); else empty_list("edit");
    op.params=op.count;
    if(project){
        need("fx",0);need("[",0);
        while(!accept("]")){
            if(op.kind!=Proc) fail("SL-F001","Only proc may declare effects");
            unsigned bit=accept("console")?FX_CONSOLE:accept("fs")?FX_READ:0;
            if(!bit) fail("SL-F001","Unsupported effect");
            need(".",0);
            if(bit==FX_READ&&is(pos,"write")) bit=FX_WRITE;
            if(!is(pos,bit==FX_READ?"read":"write")||(op.fx&bit))
                fail("SL-F001","Unsupported or repeated effect");
            pos++;op.fx|=bit;extended=true;
        }
    }else empty_list("fx");
    if(op.kind==System){
        if(op.params==op.reads) fail("SL-S001","Empty edit list");
        op.out=Unit;
        while(accept("let")) field(&op,true,false);
        need("next",0); need("[",0);
        int *tail=&op.body;
        while(!accept("]")){
            *tail=++ns;
            Stmt *s=&stmts[ns];tail=&s->next;
            s->key=name(); need(":=",0); s->val=expr(1);
        }
    }else{
        need("out",0);
        op.outdecl=pos; op.out=type();
        if(project&&op.kind==Pure&&standard_source(modules[file_id[op.name]].name)&&is(pos,"intrinsic")){
            need("intrinsic",0);op.host=true;
        }else if(project&&op.kind==Proc&&standard_source(modules[file_id[op.name]].name)){
            need("host",0);op.host=true;
        }else{
            if(op.kind==Proc){need("do",0);op.body=block(&op,1);}
            else while(accept("let")) field(&op,true,false);
            need("give",0); op.result=expr(1);
        }
    }
    need("end",op.name);
    for(int j=before+1;j<=nb;j++){
        Branch *b=branches+j;
        int tok0=b->first;
        b->first=op.count;
        for(int k=0;k<b->count;k++){
            if(op.count>=LOCALS) fail("SL-V001","Too many bindings");
            if(nf>=LIMIT) fail("SL-V001","Pattern field limit");
            fields[nf++]=(Field){.name=tok0+k,.decl=tok0+k,.pattern=true};
            op.count++;
        }
    }
    if(project&&op.pub&&!op.instance){
        if(!public_type(op.out)) error_at("SL-I009",op.outdecl,"Public output exposes a private type");
        for(int i=0;i<op.params;i++){
            Field f=fields[op.first+i];
            if(!public_type(f.type)) error_at("SL-I009",f.decl,"Public input exposes a private type");
        }
    }
    op.last_node=nodes;
    if(op.arity&&!op.instance) templates[template_count++]=op;
    else ops[no++]=op;
    active=NULL;
}
// Replay a validated op with its original tokens and fresh expression slots.
// No call is expanded recursively here. analyze() drains the appended ops.
Op *instantiate(Op *def,Type *args){
    int before=no;
    replay=def;arguments=args;pos=def->start;
    if(!setjmp(recovery)) declaration();
    active=NULL;replay=NULL;arguments=NULL;
    return no==before?NULL:ops+before;
}
void parse(void){
    if(setjmp(recovery)) return;
    need("module",0); name();
    while(accept(".")) name();
    if(pos==nt) fail("SL-P001","Expected op declaration");
    parse_from(pos);
}
void parse_from(volatile int first){
    pos=first;
    if(pos==nt){error_at("SL-P001",pos,"Expected declaration");return;}
    while(pos<nt && errors<ERRORS){
        if(no+template_count==OPS){error_at("SL-V001",pos,"Operation limit exceeded");return;}
        int start=pos;
        // Only complete operations enter the symbol table.
        if(!setjmp(recovery)) declaration();
        else{
            if(pos==start) pos++;
            while(pos<nt && !is(pos,"op") && !is(pos,"pub") && !(m2&&in_words(pos,"system proc"))) pos++;
        }
    }
}
