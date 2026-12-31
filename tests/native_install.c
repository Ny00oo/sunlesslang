#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../native/install.h"

int main(void){
    Byte pair[1024]={0xeb,0x3c,0x90,'S','U','N','L','E','S','S',' ',
                     0,2,1,1,0,2,0,2,0,64,0xf8,64,0};
    pair[510]=0x55;
    pair[511]=0xaa;
    memcpy(pair+512,"SUNLESS-EMPTY-1",16);
    assert(install_plan(pair,1024)==16384);
    assert(!install_plan(NULL,1024) && !install_plan(pair,1025));
    for(unsigned i=0;i<1024;i++){
        assert(!install_plan(pair,i));
        if(i>=24 && i<510) continue;
        pair[i]^=1;
        assert(!install_plan(pair,1024));
        pair[i]^=1;
    }
    memcpy(pair+512,"SUNLESS-SAVE-V1",16);
    assert(!install_plan(pair,1024));
    puts("Installation boundaries, target label and SaveFS exclusion OK");
}
