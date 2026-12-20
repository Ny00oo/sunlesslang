#include "vm.h"

// These constant bytes outlive the frontend only until the module is saved.
static char strings[BYTES+LIMIT];
static size_t used;

static bool literal(Operand *d,int h){
    const char *p=src+tok[h].a;
    d->op=VNUM;
    if(d->out==U64) d->bits=strtoull(p,NULL,10);
    else if(d->out==Real){
        float x=strtof(p,NULL);
        uint32_t bits;
        memcpy(&bits,&x,4);
        d->bits=bits;
    }else if(d->out==Double){
        double x=strtod(p,NULL);
        memcpy(&d->bits,&x,8);
    }else{
        d->op=VTEXT;
        int n=tok[h].b-tok[h].a-2;
        if(used+n+1>sizeof strings) return false;
        d->text=strings+used;
        for(int j=1;j<=n;j++){
            char c=p[j];
            if(c=='\\'){
                c=p[++j];
                if(c=='n') c='\n';
                else if(c=='r') c='\r';
                else if(c=='t') c='\t';
            }
            strings[used++]=c;
        }
        strings[used++]=0;
    }
    return true;
}
static bool describe_value(Operand *d,Expr e){
    int h=e.head;
    d->out=e.type;
    if(h==e.first) return literal(d,h);
    if(is(h,"list")) d->op=VLIST;
    else if(is(h,"append")) d->op=VAPPEND;
    else if(is(h,"length")) d->op=VLENGTH;
    else if(is(h,"at")) d->op=VAT;
    else if(is(h,"toBytes")) d->op=VBYTES;
    else if(is(h,"make")) d->op=VMAKE;
    else if(is(h,"with")) d->op=VWITH;
    else if(is(h,"tag")){d->op=VTAG;d->slot=e.slot;}
    else if(is(h,"get")){d->op=VGET;d->slot=e.slot;}
    else if(is(h,"byteLength")) d->op=VLEN;
    else{
        static const char *names[]={"add","sub","mul","div","rem","neg","min","max",
                                    "eq","ne","lt","le","gt","ge"};
        for(int i=ADD;i<=GE;i++) if(is(h,names[i-ADD])) d->op=i;
    }
    for(int a=e.child;a;a=tree[a].next){
        int i=d->n++;
        if(i>MEMBERS) return false;
        d->input[i]=tree[a].type;
        if(d->op==VMAKE||(d->op==VWITH&&i)) d->field[i]=(unsigned char)tree[a].aux;
    }
    return true;
}
bool lower(void){
    for(int pc=0;pc<nc;pc++){
        Ins *ins=code+pc;
        if(ins->code==VALUE){
            if(!describe_value(operands+pc,tree[ins->arg])) return false;
            ins->arg=pc;
        }else if(ins->code==UNPACK){
            Branch b=branches[ins->arg];
            patterns[pc]=(Pattern){b.first,b.count,b.index};
            ins->arg=pc;
        }
    }
    return true;
}
