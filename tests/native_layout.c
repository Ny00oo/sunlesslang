/* Exercise the exact freestanding validators with host sanitizers. */
#include "../native/check.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void elf_cases(void){
    /* Deliberately misalign the input. */
    Byte storage[3*PAGE+1]={0}, *p=storage+1;
    Elf e={.ident={127,'E','L','F',2,1,1},.type=2,.machine=62,.version=1,
           .entry=BASE,.ph=64,.size=64,.stride=56,.count=2};
    Segment original[]={{1,5,PAGE,BASE,BASE,64,PAGE,PAGE},
                        {1,4,2*PAGE,BASE+PAGE,BASE+PAGE,32,32,PAGE}};
    Segment result[2];
    memcpy(p,&e,sizeof e);
    memcpy(p+64,original,sizeof original);
    const U64 n=2*PAGE+32;
    assert(decode_segments(p,n,result));
    assert(result[0].mem==PAGE && result[1].file==32);
    for(U64 i=0;i<n;i++) assert(!decode_segments(p,i,result));
    for(unsigned i=0;i<8;i++){
        Segment bad=original[1];
        switch(i){
        case 0: bad.flags=7; break;
        case 1: bad.pa=bad.va=BASE; break;
        case 2: bad.off=UINT64_MAX-(PAGE-1); break;
        case 3: bad.off=PAGE; break;
        case 4: bad.mem=UINT64_MAX; break;
        case 5: bad.file=33; break;
        case 6: bad.align=1; break;
        case 7: bad.type=2; break;
        }
        memcpy(p+64+56,&bad,sizeof bad);
        assert(!decode_segments(p,n,result));
    }
}

static void map_cases(void){
    static Boot b={MAGIC,1,64,64+7*24,7,24,INFO,BASE,TOP,0,0,{
        {PAGE,BASE-PAGE,FREE,0}, {BASE,PAGE,CODE,0}, {BASE+PAGE,PAGE,RODATA,0},
        {INFO,STACK-INFO,INFO_MEM,0}, {STACK,TOP-STACK,STACK_MEM,0},
        {TABLES,COPY-TABLES,PAGES,0}, {COPY,END-COPY,DATA,0}
    },{0}};
    const U32 size=b.size;
    assert(valid_layout(&b,size));
    for(U32 i=0;i<size;i++) assert(!valid_layout(&b,i));
    for(U32 i=0;i<size*8;i++){
        Byte *v=(Byte *)&b+i/8;
        *v^=(Byte)(1u<<(i%8));
        if(valid_layout(&b,size)){
            assert(b.count==7);
            U64 end=0;
            for(U32 j=0;j<b.count;j++){
                assert(b.rows[j].base>=end);
                assert(b.rows[j].length<=LIMIT-b.rows[j].base);
                end=b.rows[j].base+b.rows[j].length;
            }
        }
        *v^=(Byte)(1u<<(i%8));
    }
    b.rows[0].length+=PAGE;
    assert(!valid_layout(&b,size));
    b.rows[0].length=UINT64_MAX-4095;
    assert(!valid_layout(&b,size));
}

int main(void){
    elf_cases();
    map_cases();
    puts("Native ELF and SUNBOOT validators OK");
}
