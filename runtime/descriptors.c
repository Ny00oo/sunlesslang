#include "vm.h"
#include <math.h>

_Static_assert(sizeof(float)==4 && sizeof(double)==8,"SLB2 requires 32/64-bit floats");
Operand operands[CODEMAX];
Pattern patterns[CODEMAX];

static bool number(const Operand *d){
    if(d->out==U64) return true;
    if(d->out==Real){
        uint32_t bits=(uint32_t)d->bits;
        float x;
        memcpy(&x,&bits,4);
        return bits==d->bits&&isfinite(x);
    }
    if(d->out!=Double) return false;
    double x;
    memcpy(&x,&d->bits,8);
    return isfinite(x);
}
bool validate_operand(const Operand *d){
    if(d->out<Int||d->out>=ntypes||d->n<0||d->n>MEMBERS+1) return false;
    int op=d->op,n=d->n,t=d->input[0],slot=d->slot;
    if(slot<0||(slot&&op!=VGET&&op!=VTAG)) return false;
    for(int i=0;i<n;i++){
        if(d->input[i]<Int||d->input[i]>=ntypes) return false;
        if(d->field[i]&&op!=VMAKE&&!(op==VWITH&&i)) return false;
    }
    Data *out=data+d->out;
    if(op>=VLIST&&op<=VBYTES){
        if(!slb4) return false;
        if(op==VLIST) return n==0&&out->element;
        if(!n||!data[t].element) return false;
        Type item=data[t].element;
        if(op==VAPPEND) return n==2&&d->out==t&&d->input[1]==item;
        if(op==VLENGTH) return n==1&&d->out==U64;
        if(strncmp(out->name,"Option<",7)||out->count!=2) return false;
        Type inner=out->arms[0].types[0];
        if(op==VAT) return n==2&&d->input[1]==U64&&copyable(item)&&inner==item;
        return n==1&&item==U64&&data[inner].binary;
    }
    if(op==VTEXT) return !n&&d->out==Text&&d->text&&valid_utf8(d->text);
    if(op==VNUM) return !n&&number(d);
    if(op==VMAKE||op==VWITH){
        Arm *a=out->arms;
        bool seen[MEMBERS]={0};
        if(!out->record) return false;
        if(op==VMAKE&&n!=a->count) return false;
        if(op==VWITH&&(n<2||t!=d->out)) return false;
        for(int i=op==VWITH;i<n;i++){
            int j=d->field[i];
            if(j>=a->count||seen[j]||a->types[j]!=d->input[i]) return false;
            seen[j]=true;
        }
        return true;
    }
    if(op==VTAG){
        if(out->record||slot>=out->count) return false;
        Arm *a=out->arms+slot;
        if(n!=a->count) return false;
        for(int i=0;i<n;i++) if(a->types[i]!=d->input[i]) return false;
        return true;
    }
    if(op==VGET) return n==1&&data[t].record&&slot<data[t].arms[0].count&&
        (int)data[t].arms[0].types[slot]==d->out&&copyable((Type)d->out);
    if(op==VLEN) return n==1&&(t==Text||data[t].binary||data[t].view)&&d->out==U64;
    if(op<ADD||op>GE||n!=(op==NEG?1:2)||(n==2&&t!=d->input[1])) return false;
    if(op==EQ||op==NE) return t>Unit&&d->out==Bool;
    if(t==U64){if(op==NEG) return false;}
    else if(!floating((Type)t)||op==REM) return false;
    return d->out==(op>=LT?Bool:t);
}
