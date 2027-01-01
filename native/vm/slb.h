#pragma once
#include "digest.h"
#include "../../runtime/opcode.h"

/* Closed, effect-free SLB4 profile. No host instruction or heap object can
   enter execution. All scratch space belongs to the current user process. */
enum { N_FN=16, N_INS=240, N_LOC=16, N_STACK=32, N_DEPTH=16, N_STEPS=100000 };
enum { I32_T=1, BOOL_T, UNIT_T };
enum { VM_OK, VM_FORMAT, VM_HASH, VM_POLICY, VM_FLOW, VM_STEPS, VM_DEPTH,
       VM_OVERFLOW, VM_ZERO, VM_RESOURCE, VM_FAULT };
typedef struct {
    unsigned start,end,params,count,out,name,len;
    uint8_t types[N_LOC];
} Fn;
typedef struct { unsigned op; int32_t arg; } Op;
typedef struct {
    uint8_t types[N_STACK],height;
    uint16_t live;
    bool known,queued;
} Shape;
typedef struct {
    unsigned fn,pc,sp;
    int32_t local[N_LOC],stack[N_STACK];
} Activation;
typedef struct {
    Fn fn[N_FN];
    Op code[N_INS];
    Shape states[N_INS];
    unsigned pending[N_INS],tail,entry,nf,nc,steps;
    Activation frames[N_DEPTH];
    int32_t result;
} Machine;
_Static_assert(sizeof(Machine)<=7*4096,"VM scratch quota");
typedef struct { const uint8_t *p; unsigned at,end; } Reader;
static uint32_t word(Reader *r){
    if(r->end-r->at<4) return UINT32_MAX;
    const uint8_t *p=r->p+r->at;
    r->at+=4;
    return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static bool same(const uint8_t *a,const uint8_t *b,unsigned n){
    for(unsigned i=0;i<n;i++) if(a[i]!=b[i]) return false;
    return true;
}
static unsigned decode(Machine *m,const uint8_t *bytes,unsigned size){
    if(size>4096) return VM_RESOURCE;
    if(!bytes || size<48) return VM_FORMAT;
    Reader r={bytes,0,size-32};
    if(word(&r)!=0x34424c53) return VM_FORMAT;
    if(!slb_digest(bytes,r.end)) return VM_HASH;
    m->nf=word(&r); m->nc=word(&r);
    if(!m->nf || !m->nc) return VM_FORMAT;
    if(m->nf>N_FN || m->nc>N_INS) return VM_RESOURCE;
    if(word(&r)!=8) return VM_POLICY;
    unsigned start=0;
    m->entry=N_FN;
    for(unsigned i=0;i<m->nf;i++){
        Fn *f=m->fn+i;
        f->len=word(&r); f->name=r.at;
        if(!f->len || f->len>63 || f->len>r.end-r.at) return VM_FORMAT;
        for(unsigned j=0;j<f->len;j++){
            uint8_t c=bytes[r.at++];
            if(c!='_' && !(c>='a'&&c<='z') && !(c>='A'&&c<='Z') &&
               !(j && c>='0'&&c<='9')) return VM_POLICY;
        }
        for(unsigned j=0;j<i;j++)
            if(m->fn[j].len==f->len && same(bytes+f->name,bytes+m->fn[j].name,f->len))
                return VM_FORMAT;
        f->start=start;
        start=f->end=word(&r);
        f->params=word(&r);
        unsigned reads=word(&r);
        f->count=word(&r); f->out=word(&r);
        if(word(&r) || reads!=f->params) return VM_POLICY;
        if(start<=f->start || start>m->nc || f->params>f->count) return VM_FORMAT;
        if(f->count>N_LOC) return VM_RESOURCE;
        if(f->out<I32_T || f->out>UNIT_T) return VM_POLICY;
        for(unsigned j=0;j<f->count;j++){
            unsigned t=word(&r);
            if(t<I32_T || t>UNIT_T) return VM_POLICY;
            f->types[j]=(uint8_t)t;
        }
        if(f->len==4 && same(bytes+f->name,(const uint8_t *)"Main",4)){
            if(f->params || f->out!=I32_T) return VM_POLICY;
            m->entry=i;
        }
    }
    if(start!=m->nc || m->entry==N_FN || r.end-r.at!=16*m->nc) return VM_FORMAT;
    for(unsigned i=0;i<m->nf;i++){
        Fn *f=m->fn+i;
        for(unsigned pc=f->start;pc<f->end;pc++){
            unsigned op=word(&r),a=word(&r);
            unsigned line=word(&r),col=word(&r);
            if(!line || line>INT32_MAX || !col || col>INT32_MAX) return VM_FORMAT;
            if(op>RET && op!=MOVE && op!=CLEAR) return VM_POLICY;
            switch(op){
                case ICON:break;
                case BCON:if(a>1) return VM_FORMAT;break;
                case MOVE:case CLEAR:case LOAD:case STORE:if(a>=f->count) return VM_FORMAT;break;
                case CALL:if(a>=m->nf) return VM_FORMAT;break;
                case JZ:case JMP:if(a<f->start || a>=f->end) return VM_FORMAT;break;
                default:if(a) return VM_FORMAT;
            }
            m->code[pc]=(Op){op,(int32_t)a};
        }
    }
    return VM_OK;
}
static bool merge(Machine *m,const Fn *f,unsigned pc,const Shape *s){
    if(pc<f->start || pc>=f->end) return false;
    Shape *old=m->states+pc;
    if(old->known){
        if(old->height!=s->height || !same(old->types,s->types,s->height)) return false;
        uint16_t live=old->live&s->live;
        if(live==old->live) return true;
        old->live=live;
    }else{
        *old=*s;
        old->known=true;
        old->queued=false;
    }
    if(!old->queued){
        old->queued=true;
        m->pending[m->tail++]=pc;
    }
    return true;
}
static bool take(Shape *s,unsigned type){
    return s->height && s->types[--s->height]==type;
}
static bool give(Shape *s,unsigned type){
    if(s->height==N_STACK) return false;
    s->types[s->height++]=(uint8_t)type;
    return true;
}
static bool verify_function(Machine *m,const Fn *f){
    Shape s={0};
    s.live=(uint16_t)((1u<<f->params)-1);
    if(!merge(m,f,f->start,&s)) return false;
    while(m->tail){
        unsigned pc=m->pending[--m->tail];
        m->states[pc].queued=false;
        s=m->states[pc];
        unsigned op=m->code[pc].op,a=(unsigned)m->code[pc].arg;
        switch(op){
            case ICON:case BCON:case UCON:if(!give(&s,op+1)) return false;break;
            case LOAD:case MOVE:
                if(!(s.live&(1u<<a)) || !give(&s,f->types[a])) return false;
                if(op==MOVE) s.live&=~(1u<<a);
                break;
            case CLEAR:s.live&=~(1u<<a);break;
            case STORE:if(!take(&s,f->types[a])) return false;s.live|=1u<<a;break;
            case JZ:if(!take(&s,BOOL_T) || !merge(m,f,a,&s)) return false;break;
            case JMP:if(!merge(m,f,a,&s)) return false;continue;
            case CALL:{
                Fn *c=m->fn+a;
                for(unsigned j=c->params;j;j--) if(!take(&s,c->types[j-1])) return false;
                if(!give(&s,c->out)) return false;
                break;
            }
            case RET:if(!take(&s,f->out) || s.height) return false;continue;
            case NEG:case NOT:
                if(!s.height || s.types[s.height-1]!=(op==NEG?I32_T:BOOL_T)) return false;
                break;
            default:{
                if(s.height<2) return false;
                unsigned t=op==EQ || op==NE?s.types[s.height-1]:I32_T;
                if(!take(&s,t) || !take(&s,t) || !give(&s,op>=EQ?BOOL_T:I32_T)) return false;
            }
        }
        if(!merge(m,f,pc+1,&s)) return false;
    }
    return true;
}

static unsigned validate_module(Machine *m,const uint8_t *bytes,unsigned size){
    for(unsigned j=0;j<sizeof *m;j++) ((volatile uint8_t *)m)[j]=0;
    unsigned status=decode(m,bytes,size);
    if(status) return status;
    for(unsigned i=0;i<m->nf;i++) if(!verify_function(m,m->fn+i)) return VM_FLOW;
    return VM_OK;
}
static unsigned execute_entry(Machine *m,const uint8_t *bytes,unsigned size,unsigned square){
    unsigned status=validate_module(m,bytes,size);
    if(status) return status;
    unsigned depth=0;
    /* The Console can call only the verified pure Square(I32) entry. */
    if(square){
        const Fn *f=m->fn;
        if(square<2 || square>9 || f->len!=6 ||
           !same(bytes+f->name,(const uint8_t *)"Square",6) ||
           f->params!=1 || f->types[0]!=I32_T || f->out!=I32_T) return VM_POLICY;
        m->entry=0;
        m->frames[0].local[0]=(int32_t)square;
    }
    m->frames[0].fn=m->entry;
    m->frames[0].pc=m->fn[m->entry].start;
    while(m->steps<N_STEPS){
        Activation *f=m->frames+depth;
        if(f->pc>=m->fn[f->fn].end || f->sp!=m->states[f->pc].height) return VM_FAULT;
        Op in=m->code[f->pc++];
        m->steps++;
        int32_t *s=f->stack,a=in.arg;
        switch(in.op){
            case ICON:case BCON:case UCON:s[f->sp++]=a;break;
            case LOAD:case MOVE:
                s[f->sp++]=f->local[a];
                if(in.op==MOVE) f->local[a]=0;
                break;
            case STORE:f->local[a]=s[--f->sp];break;
            case CLEAR:f->local[a]=0;break;
            case JMP:f->pc=(unsigned)a;break;
            case JZ:if(!s[--f->sp]) f->pc=(unsigned)a;break;
            case CALL:{
                if(depth+1>=N_DEPTH) return VM_DEPTH;
                Activation *c=m->frames+(++depth);
                c->fn=(unsigned)a; c->pc=m->fn[a].start; c->sp=0;
                for(unsigned j=m->fn[a].params;j;j--) c->local[j-1]=s[--f->sp];
                break;
            }
            case RET:
                if(!depth){m->result=s[0];return VM_OK;}
                f=m->frames+(--depth);
                f->stack[f->sp++]=s[0];
                break;
            case NOT:s[f->sp-1]=!s[f->sp-1];break;
            default:{
                int64_t y=s[--f->sp],x=in.op==NEG?0:s[--f->sp],z;
                if(in.op==DIV || in.op==REM){
                    if(!y) return VM_ZERO;
                    if(x==INT32_MIN && y==-1) return VM_OVERFLOW;
                }
                switch(in.op){
                    case ADD:z=x+y;break;
                    case NEG:case SUB:z=x-y;break;
                    case MUL:z=x*y;break;
                    case DIV:z=x/y;break;
                    case REM:z=x%y;break;
                    case MIN:z=x<y?x:y;break;
                    case MAX:z=x>y?x:y;break;
                    case EQ:z=x==y;break;
                    case NE:z=x!=y;break;
                    case LT:z=x<y;break;
                    case LE:z=x<=y;break;
                    case GT:z=x>y;break;
                    case GE:z=x>=y;break;
                    default:return VM_FAULT;
                }
                if(z<INT32_MIN || z>INT32_MAX) return VM_OVERFLOW;
                s[f->sp++]=(int32_t)z;
            }
        }
    }
    return VM_STEPS;
}
static inline unsigned execute_module(Machine *m,const uint8_t *bytes,unsigned size){
    return execute_entry(m,bytes,size,0);
}
