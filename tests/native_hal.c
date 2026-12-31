#define HOST_MEMORY_TEST
#include "../native/hal_contract.h"
#include "../runtime/watchdog.h"
#include <assert.h>
#include <stdio.h>

/* Model a pinned 1/1 namespace with two small, sparse test banks. */
static Byte banks[2][2][SECTOR];
static U64 now,until;
static unsigned waits,flushes,diagnostic;
static bool io(void *ctx,unsigned op,U32 sector,Byte *data){
    (void)ctx;
    if(op==SYNC_BLOCK){flushes++;return true;}
    assert(sector>=1+6*SLOT && sector<VOLUME);
    unsigned index=sector-(1+6*SLOT);
    assert(index%SLOT<2);
    Byte *p=banks[index/SLOT][index%SLOT];
    if(op==READ_BLOCK) memcpy(data,p,SECTOR);
    else if(op==WRITE_BLOCK) memcpy(p,data,SECTOR);
    else return false;
    return true;
}
static U64 timestamp(void *ctx){(void)ctx;return now;}
static bool wait_for(void *ctx,U64 target){
    (void)ctx;
    if(target<now) return false;
    waits++;
    now=target;
    return true;
}
static void note(void *ctx,unsigned code){(void)ctx;diagnostic=code;}
const char *watch_poll(void){return now<until?NULL:"SL-R007";}
int main(void){
    Directory d={.magic=SAVE_MAGIC,.scope=3,.generation=1};
    d.check=fingerprint(2166136261u,(Byte *)&d,508);
    memcpy(banks[0][0],&d,sizeof d);
    HalServices svc={NULL,timestamp,wait_for,note,&until};
    unsigned failure=hal_contract(svc,(Store){io,NULL,1,1});
    if(failure){fprintf(stderr,"HAL check failed at %u\n",failure);return 1;}
    assert(waits==1 && flushes==10 && diagnostic==179 && !until);
    Hal h={.services=svc};
    assert(hal_codec_begin(&h,1) && !watch_poll());
    now++;
    assert(watch_poll()!=NULL);
    hal_codec_end(&h);
    now=INT64_MAX;
    assert(!hal_wait(&h,1,HAL_HZ));
    now++;
    int64_t result;
    assert(!hal_time(&h,&result));
    puts("HAL frame, time, events, scope, storage, cancellation and C services OK");
}
