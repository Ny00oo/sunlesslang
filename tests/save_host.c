#include "storage/save.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void){
    SaveScope s={{'A'},63},other={{'B'},63};
    uint8_t a[63],b[63];
    SaveBytes old={a,sizeof a},current={b,sizeof b},none={0};
    SaveView v={{(const uint8_t *)"abc",3},1,3},result;
    assert(save_encode(&s,v,a,sizeof a)==SAVE_OK);
    /* Independent CRC-32 fixture for the canonical little-endian envelope. */
    assert(!memcmp(a+56,"\xe9\x94\xc1\xb2",4));
    v.generation=UINT64_MAX;
    v.payload.data=(const uint8_t *)"new";
    assert(save_encode(&s,v,b,sizeof b)==SAVE_OK);
    assert(save_select(&s,current,old,&result)==SAVE_OK);
    assert(result.generation==UINT64_MAX&&result.schema==3&&!memcmp(result.payload.data,"new",3));
    for(size_t i=0;i<sizeof b;i++){
        assert(save_select(&s,old,(SaveBytes){b,i},&result)==SAVE_OK);
        assert(result.generation==1&&!memcmp(result.payload.data,"abc",3));
        b[i]^=1;
        assert(save_select(&s,current,none,&result)==(i>=4&&i<8?SAVE_VERSION:SAVE_INVALID));
        assert(!result.payload.data&&!result.generation);
        b[i]^=1;
    }
    b[62]^=1;
    assert(save_select(&s,current,old,&result)==SAVE_OK&&result.generation==1);
    b[62]^=1;
    b[4]=2;
    assert(save_select(&s,old,current,&result)==SAVE_VERSION);
    assert(save_select(&other,old,none,&result)==SAVE_FOREIGN);
    assert(save_select(&s,old,old,&result)==SAVE_OK);
    v.generation=1;
    assert(save_encode(&s,v,b,sizeof b)==SAVE_OK);
    assert(save_select(&s,old,current,&result)==SAVE_CONFLICT);
    s.quota=62;
    assert(save_select(&s,old,none,&result)==SAVE_LIMIT);
    assert(save_encode(&s,v,a,sizeof a)==SAVE_LIMIT);
    s.quota=SIZE_MAX;
    assert(save_encode(&s,v,a,62)==SAVE_LIMIT);
    v.payload.size=SIZE_MAX;
    assert(save_encode(&s,v,a,SIZE_MAX)==SAVE_LIMIT);
    assert(save_select(&s,old,none,&result)==SAVE_OK);
    v.payload=none;
    assert(save_encode(&s,v,b,sizeof b)==SAVE_OK);
    assert(save_select(&s,current,none,&result)==SAVE_INVALID);
    assert(save_select(&s,(SaveBytes){b,SAVE_HEADER},none,&result)==SAVE_OK);
    assert(!result.payload.size);
    v.generation=0;
    assert(save_encode(&s,v,b,sizeof b)==SAVE_INVALID);
    s.app[0]=0;
    assert(save_select(&s,old,none,&result)==SAVE_INVALID);
    puts("Save v1: CRC, scope, limits, conflicts and 63 interrupted writes OK");
}
