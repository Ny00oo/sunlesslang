#include "sun.h"

// Each live slot has at most one owner. A positive token marks the move site.
typedef struct {int moved[LOCALS]; bool handled[LOCALS];} State;
static Op *owner;
static int loans[LOCALS];
static bool view_option(Type t){
    return data[t].count==2 && !strncmp(data[t].name,"Option<",7)
        && data[data[t].arms[0].types[0]].view;
}
static Field *base;
static bool is_result(int i){return data[base[i].type].result;}
static void merge(State *a,const State *b){
    for(int i=0;i<owner->count;i++){
        if(b->moved[i]) a->moved[i]=b->moved[i];
        a->handled[i]&=b->handled[i];
    }
}
static void use(State *s,int id,bool borrow);
static void arguments(State *s,int a,Op *callee){
    bool loan[LOCALS]={0};
    for(int j=0;a;j++,a=tree[a].next){
        bool byref=callee&&j>=callee->inputs;
        if(byref) loan[tree[a].slot]=true;
        use(s,a,byref);
    }
    for(int i=0;i<owner->count;i++) if(loan[i]&&s->moved[i])
        error_at("SL-M002",base[i].name,"Cannot lend a moved value");
}
static void use(State *s,int id,bool borrow){
    Expr e=tree[id];
    int h=e.head,a=e.child;
    if(view_option(e.type)){
        error_at("SL-M004",h,"Match the view constructor directly");
        return;
    }
    if(e.first==h){
        if(tok[h].kind!=Word||in_words(h,"true false unit")) return;
        int i=e.slot;
        if(s->moved[i]) issue("SL-M001",h,h,"Use after move",NULL,NULL,s->moved[i]);
        if(!borrow&&!copyable(e.type)) error_at("SL-M003",h,"Use explicit take for owned data");
        if(!borrow&&is_result(i)) s->handled[i]=true;
        return;
    }
    if(is(h,"take")){
        int i=tree[a].slot;
        use(s,a,true);
        if(data[e.type].view||loans[i]) error_at("SL-M004",h,"Cannot move a view or its borrowed source");
        else if(i>=owner->inputs&&i<owner->params) error_at("SL-M002",h,"Cannot move a borrowed place");
        else if(!copyable(e.type)) s->moved[i]=h;
        s->handled[i]=true;
        return;
    }
    if(is(h,"at")){use(s,a,true);use(s,tree[a].next,false);return;}
    if(in_words(h,"get byteLength length toBytes")){use(s,a,true);return;}
    if(in_words(h,"if and or")){
        use(s,a,false);
        State other=*s;
        int b=tree[a].next;
        use(s,b,false);
        if(is(h,"if")) use(&other,tree[b].next,false);
        merge(s,&other);
        return;
    }
    if(is(h,"match")){
        int source=-1;
        if(view_option(tree[a].type)){
            Expr *ctor=tree+a;
            Op *op=builtin(ctor->head)?NULL:resolve(ctor->head);
            if(!op||!op->host){
                error_at("SL-M004",h,"Expected direct view constructor");
                return;
            }
            arguments(s,ctor->child,op);
            int last=ctor->child;
            while(tree[last].next) last=tree[last].next;
            source=tree[last].slot;
        }else use(s,a,false);
        State joined=*s;
        bool all_ignored=true;
        for(int j=e.arm;j;j=branches[j].next){
            Branch b=branches[j];State path=*s;
            for(int i=0;i<b.count;i++) path.handled[b.first+i]=!is_result(b.first+i);
            for(int i=0;i<b.count;i++) if(!is(base[b.first+i].name,"_")) all_ignored=false;
            bool loan=source>=0&&b.index==0;
            if(loan) loans[source]++;
            use(&path,b.body,false);
            if(loan) loans[source]--;
            for(int i=0;i<b.count;i++){
                int k=b.first+i;
                if(is_result(k)&&!path.handled[k]) error_at("SL-T004",base[k].name,"Unhandled Result in pattern");
            }
            if(j==e.arm) joined=path; else merge(&joined,&path);
        }
        if(data[tree[a].type].result&&all_ignored)
            error_at("SL-T004",h,"Result payloads cannot both be discarded");
        *s=joined;return;
    }
    if(in_words(h,"eq ne")){
        for(;a;a=tree[a].next) use(s,a,true);
        return;
    }
    arguments(s,a,builtin(h)?NULL:resolve(h));
}
static void pending(State *s){
    for(int i=0;i<owner->count;i++)
        if(is_result(i)&&!s->handled[i]) error_at("SL-T004",base[i].name,"Unhandled Result");
}
static bool block(State *s,int id){
    bool exit=false;
    for(;id;id=stmts[id].next){
        Stmt t=stmts[id]; int k=t.key;
        if(in_words(k,"run try")) arguments(s,t.val,resolve(t.callee));
        else use(s,t.val,false);
        if(in_words(k,"var let run try set")){
            if(is(k,"set")&&is_result(t.slot)&&!s->handled[t.slot])
                error_at("SL-T004",k,"Overwriting unhandled Result");
            s->moved[t.slot]=0;
            s->handled[t.slot]=!is_result(t.slot);
        }else if(is(k,"return")){
            pending(s);exit=true;
        }else if(is(k,"when")){
            State other=*s;
            bool left=block(s,t.body),right=block(&other,t.alt);
            if(left) *s=other;else if(!right) merge(s,&other);
            exit|=left&&right;
        }else{
            if(t.limit) use(s,t.limit,false);
            State path=*s;
            if(!block(&path,t.body)){
                for(int i=0;i<owner->count;i++)
                    if(base[i].name<k&&!s->moved[i]&&path.moved[i])
                        error_at("SL-M001",path.moved[i],"Move crosses loop back edge");
                if(is(k,"while")) use(&path,t.val,false);
                merge(s,&path);
            }
        }
    }
    return exit;
}
void ownership(Op *o){
    owner=o; base=fields+o->first;
    State s={0};
    for(int i=0;i<o->count;i++) s.handled[i]=i>=o->inputs||!is_result(i);
    if(o->kind==Proc) block(&s,o->body);
    else for(int i=o->params;i<o->count;i++) if(!base[i].pattern){
        use(&s,base[i].expr,false);
        s.handled[i]=!is_result(i);
    }
    if(o->kind==System){
        for(int i=o->reads;i<o->params;i++) use(&s,base[i].expr,false);
    }else use(&s,o->result,false);
    pending(&s);
}
