#ifndef SUNLESS_VM_I32_H
#define SUNLESS_VM_I32_H
#include "opcode.h"
#include <stdint.h>

enum { I32_OK,I32_ZERO,I32_OVERFLOW,I32_INVALID };
static inline int vm_i32(int op,int32_t left,int32_t right,int32_t *out){
    int64_t x=left,y=right,z;
    if((op==DIV||op==REM)&&y==0) return I32_ZERO;
    if((op==DIV||op==REM)&&x==INT32_MIN&&y==-1)
        return I32_OVERFLOW;
    switch(op){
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
        default:return I32_INVALID;
    }
    if(z<INT32_MIN||z>INT32_MAX) return I32_OVERFLOW;
    *out=(int32_t)z;
    return I32_OK;
}
#endif
