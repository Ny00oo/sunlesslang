#include "../runtime/diagnostic.h"
#include "vm.h"
#include <setjmp.h>
static jmp_buf overflow;

// Jumps refer to instruction indices, resolved after the target is emitted.
static int emit(int op,int arg,int token){
    if(nc==CODEMAX) longjmp(overflow,1);
    code[nc]=(Ins){op,arg,tok[token].line,tok[token].col};
    return nc++;
}
static void expression(int id){
    Expr e=tree[id];
    int h=e.head;
    if(h==e.first){
        if(tok[h].kind==Decimal||tok[h].kind==String||(tok[h].kind==Num&&e.type==U64)) emit(VALUE,id,h);
        else if(tok[h].kind==Num) emit(ICON,(int)strtol(src+tok[h].a,NULL,10),h);
        else if(in_words(h,"true false")) emit(BCON,is(h,"true"),h);
        else if(is(h,"unit")) emit(UCON,0,h);
        else emit(LOAD,e.slot,h);
        return;
    }
    if(is(h,"take")){
        int slot=tree[e.child].slot;
        emit(copyable(e.type)?LOAD:MOVE,slot,h);
        return;
    }
    if(is(h,"match")){
        expression(e.child);
        int jumps[MEMBERS],n=0;
        for(int j=e.arm;j;j=branches[j].next){
            Branch b=branches[j];
            int next=0;
            if(b.next){
                emit(ISTAG,b.index,b.name);
                next=emit(JZ,0,b.name);
            }
            emit(UNPACK,j,b.name);
            expression(b.body);
            for(int i=b.count-1;i>=0;i--) emit(CLEAR,b.first+i,b.name);
            if(b.next){
                jumps[n++]=emit(JMP,0,b.name);
                code[next].arg=nc;
            }
        }
        while(n) code[jumps[--n]].arg=nc;
        return;
    }
    if(in_words(h,"if and or")){
        int a=e.child,b=tree[a].next;
        expression(a);
        int branch=emit(JZ,0,h);
        if(is(h,"or")) emit(BCON,1,h); else expression(b);
        int done=emit(JMP,0,h);
        code[branch].arg=nc;
        if(is(h,"and")) emit(BCON,0,h);
        else expression(is(h,"or")?b:tree[b].next);
        code[done].arg=nc;
        return;
    }
    for(int a=e.child;a;a=tree[a].next) expression(a);
    if(in_words(h,"make with get tag byteLength list append length at toBytes")||
       (builtin(h)&&tree[e.child].type>Unit)){
        emit(VALUE,id,h);return;
    }
    static const char *names[]={"add","sub","mul","div","rem","neg","min","max",
                                "eq","ne","lt","le","gt","ge","not"};
    for(int i=ADD;i<=NOT;i++) if(is(h,names[i-ADD])){emit(i,0,h);return;}
    emit(CALL,e.arity?e.target:(int)(resolve(h)-ops),h);
}
static void block(int id,bool local){
    int start_id=id;
    for(;id;id=stmts[id].next){
        Stmt s=stmts[id];
        int k=s.key;
        if(in_words(k,"run try")){
            int writes[LOCALS],n=0,i=0;
            for(int a=s.val;a;a=tree[a].next,i++){
                expression(a);
                if(i>=s.split2) writes[n++]=tree[a].slot;
            }
            emit(CALL,(int)(resolve(s.callee)-ops),k);
            while(n) emit(STORE,writes[--n],k);
            if(is(k,"try")){
                emit(ISTAG,0,k);
                int good=emit(JZ,0,k);
                emit(TRYOK,0,k);
                int done=emit(JMP,0,k);
                code[good].arg=nc;
                emit(TRYERR,0,k); emit(RET,0,k);
                code[done].arg=nc;
            }
            emit(STORE,s.slot,k);
        }else if(in_words(k,"let var set")){
            expression(s.val); emit(STORE,s.slot,k);
        }else if(is(k,"return")){
            expression(s.val); emit(RET,0,k);
        }else{
            bool range=is(k,"for");
            if(range){
                expression(s.val); emit(STORE,s.slot,k);
                expression(s.limit); emit(STORE,s.slot+1,k);
            }
            int start=nc;
            if(range){
                emit(LOAD,s.slot,k); emit(LOAD,s.slot+1,k); emit(LT,0,k);
            }else expression(s.val);
            int branch=emit(JZ,0,k);
            block(s.body,true);
            if(range){
                emit(LOAD,s.slot,k); emit(ICON,1,k); emit(ADD,0,k); emit(STORE,s.slot,k);
            }
            if(!is(k,"when")) emit(JMP,start,k);
            if(s.alt){
                int done=emit(JMP,0,k);
                code[branch].arg=nc;
                block(s.alt,true);
                code[done].arg=nc;
            }else code[branch].arg=nc;
        }
    }
    if(local&&extended){
        int indices[LOCALS],n=0;
        for(int i=start_id;i;i=stmts[i].next)
            if(in_words(stmts[i].key,"run try let var")) indices[n++]=i;
        while(n){
            Stmt s=stmts[indices[--n]];
            emit(CLEAR,s.slot,s.key);
        }
    }
}
static void copy_name(char *dst,int id){
    int n=tok[id].b-tok[id].a;
    if(n>=NAMECAP) longjmp(overflow,1);
    memcpy(dst,src+tok[id].a,(size_t)n);
    dst[n]=0;
}
bool emit_module(void){
    if(setjmp(overflow)){
        diag_error("COMPILE_ERROR","SL-V001","Bytecode or name limit","Reduce the emitted code or shorten the symbol name.");
        fputs("SL-V001 bytecode or name limit\n",stderr);
        return false;
    }
    nfn=no;
    for(int t=FirstUser;t<ntypes;t++) if(data[t].element||data[t].binary||data[t].view||data[t].reader) slb4=true;
    effects=slb4;
    int offset=0;
    for(int i=0;i<no;i++){
        Op o=ops[i];
        Function *f=functions+i;
        if(!operation_name(f->name,o.name,o.arity,o.types)) longjmp(overflow,1);
        f->start=nc; f->params=o.params; f->reads=o.reads;
        f->out=o.out; f->count=o.count;
        Field *base=fields+o.first;
        for(int j=0;j<o.count;j++){
            f->types[j]=base[j].type;
            if(j>=o.reads&&j<o.params){
                f->edits[j]=names+offset;
                copy_name(names+offset,base[j].name);
                offset+=(int)strlen(names+offset)+1;
            }
        }
        f->fx=o.fx;
        effects|=o.fx!=0;
        if(o.fx&(FX_READ|FX_WRITE)) slb4=true;
        if(o.host&&o.kind==Pure){
            static const char *names[]={"At", "Slice", "ReadU16LE", "ReadU16BE", "ReadU32LE", "ReadU32BE", "ReadU64LE", "ReadU64BE"};
            enum { NAMES=sizeof names/sizeof names[0] };
            _Static_assert(NAMES==BYTE_U64BE-BYTE_AT+1,"byte operation names");
            static const char *views[]={"Open","Sub","At","ReadU32LE","ReadU32BE"};
            enum { VIEWS=sizeof views/sizeof views[0] };
            _Static_assert(VIEWS==VIEW_U32BE-VIEW_OPEN+1,"view operation names");
            bool view=!strcmp(modules[file_id[o.name]].name,"std.view");
            int k=0,limit=view?VIEWS:NAMES;
            while(k<limit&&!is(o.name,view?views[k]:names[k])) k++;
            if(k==limit) return false;
            for(int j=0;j<o.params;j++) emit(LOAD,j,o.name);
            emit((view?VIEW_OPEN:BYTE_AT)+k,o.out,o.name);
            emit(RET,0,o.name);
            f->stop=nc;
            continue;
        }
        if(o.host&&!strcmp(modules[file_id[o.name]].name,"std.file")){
            int ins=is(o.name,"Open")?FILE_OPEN:is(o.name,"Size")?FILE_SIZE:FILE_READ_AT;
            for(int j=0;j<o.params;j++) emit(ins==FILE_OPEN?MOVE:LOAD,j,o.name);
            emit(ins,o.out,o.name);
            emit(RET,0,o.name);
            f->stop=nc;
            continue;
        }
        if(o.host&&(!strcmp(modules[file_id[o.name]].name,"std.console.ray")||
                    !strcmp(modules[file_id[o.name]].name,"std.console.gfx")||
                    !strcmp(modules[file_id[o.name]].name,"std.console.audio")||
                    !strcmp(modules[file_id[o.name]].name,"std.console.media")||
                    !strcmp(modules[file_id[o.name]].name,"std.console.draw"))){
            slb4=true;
            for(int j=0;j<o.params;j++) emit(j?LOAD:MOVE,j,o.name);
            emit(WRITE_TEXT,o.out,o.name);
            emit(RET,0,o.name);
            f->stop=nc;
            continue;
        }
        if(o.host){
            emit(MOVE,0,o.name);
            if(o.fx==FX_WRITE){
                emit(MOVE,1,o.name);
                emit(WRITE_ALL,o.out,o.name);
            }else if(o.fx==FX_READ&&in_words(o.name,"ListDir NameAt")){
                if(o.params==2) emit(LOAD,1,o.name);
                emit(READ_RANGE,o.out,o.name);
            }else if(o.fx==FX_READ){
                emit(LOAD,1,o.name);
                if(is(o.name,"ReadRange")){
                    emit(LOAD,2,o.name);
                    emit(READ_RANGE,o.out,o.name);
                }else emit(READ_ALL,o.out,o.name);
            }else emit(WRITE_TEXT,o.out,o.name);
            emit(RET,0,o.name);
            f->stop=nc;
            continue;
        }
        if(o.kind==Proc) block(o.body,false);
        else for(int j=o.params;j<o.count;j++){
            if(base[j].pattern) continue;
            expression(base[j].expr); emit(STORE,j,base[j].name);
        }
        if(o.kind==System){
            // Evaluate in declaration order. No updated field is visible to a sibling.
            for(int j=o.reads;j<o.params;j++) expression(base[j].expr);
            for(int j=o.params-1;j>=o.reads;j--) emit(STORE,j,base[j].name);
            emit(UCON,0,o.name);
        }else expression(o.result);
        emit(RET,0,o.name);
        f->stop=nc;
    }
    return true;
}
