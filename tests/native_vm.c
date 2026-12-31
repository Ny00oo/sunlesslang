#include <assert.h>
#include <stdio.h>
#include "../native/vm/slb.h"

int main(void){
    static Machine m;
    uint8_t bytes[4097];
    FILE *f=fopen("examples/native/Native.slb.hex","r");
    assert(f);
    unsigned n=0,v;
    while(fscanf(f,"%2x",&v)==1){
        assert(n<sizeof bytes);
        bytes[n++]=(uint8_t)v;
    }
    assert(feof(f) && n==606);
    fclose(f);
    assert(execute_module(&m,bytes,n)==VM_OK && m.result==385 && m.steps==195);
    for(unsigned i=0;i<n;i++){
        assert(execute_module(&m,bytes,i)!=VM_OK && !m.steps);
        for(unsigned bit=1;bit<256;bit*=2){
            bytes[i]^=bit;
            assert(execute_module(&m,bytes,n)!=VM_OK && !m.steps);
            bytes[i]^=bit;
        }
    }
    assert(execute_module(&m,bytes,sizeof bytes)==VM_RESOURCE);
    assert(execute_module(&m,bytes,n)==VM_OK && m.result==385 && m.steps==195);
    puts("Native SLB4 OK: 606 truncations, 4848 bit flips, quota and restart");
    return 0;
}
