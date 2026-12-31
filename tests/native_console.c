#include <assert.h>
#include <stdio.h>
#include "../native/console_policy.h"
#include "../native/vm/slb.h"

int main(void){
    static Machine m;
    FILE *f=fopen("examples/native/Native.slb.hex","r");
    assert(f);
    Byte code[4096];
    unsigned v,n=0;
    while(fscanf(f,"%2x",&v)==1){assert(n<sizeof code);code[n++]=(Byte)v;}
    fclose(f);
    assert(execute_module(&m,code,n)==VM_OK && m.result==385);
    for(unsigned i=2;i<=9;i++)
        assert(execute_entry(&m,code,n,i)==VM_OK && m.result==(int)(i*i));
    assert(execute_entry(&m,code,n,10)==VM_POLICY);
    for(unsigned profile=0;profile<2;profile++){
        Progress p={1,profile,0,0};
        assert(!charge(&p,profile^1));
        for(unsigned j=0;j<MAX_ROUNDS;j++) assert(charge(&p,profile));
        assert(!charge(&p,profile) && p.rounds==MAX_ROUNDS);
        for(unsigned j=0;j<=255;j++){
            p.score=j;
            assert(factor(p)>=2 && factor(p)<=9);
        }
        p.version=0;
        assert(!valid_progress(p,profile));
    }
    assert(!valid_progress((Progress){1,0,5,0},0));
    assert(!valid_progress((Progress){1,1,0,1},1));
    for(unsigned i=0;i<256;i++) assert((digit(i)<=9)==(i>=2 && i<=11));
    puts("Console limits, profile isolation, input and SLB4 questions OK");
}
