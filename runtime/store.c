#define _GNU_SOURCE
#include "storage/store.h"
#include "watchdog.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BANKS=8, APP_QUOTA=SAVE_MAX };
static SaveScope scope;
static bool active;

void store_checkpoint(const char *phase){
#ifdef SUNLESS_STAGE_TEST
    const char *test=getenv("SUNLESS_SAVE_STOP");
    if(test&&!strcmp(test,phase)){
        fprintf(stderr,"save %s\n",phase);
        fflush(stderr);
        for(;;) (void)getchar();
    }
#else
    (void)phase;
#endif
}

bool store_active(void){return active;}

bool store_grant(const char *root,const char *id){
    if(active||!root||!*root||!id||!*id||strlen(id)>30||
       id[strspn(id,"abcdefghijklmnopqrstuvwxyz0123456789_-")]) return false;
    char directory[36];
    snprintf(directory,sizeof directory,"app-%s",id);
    if(banks_open(root,directory)) return false;
    if(atexit(banks_close)){banks_close();return false;}
    memcpy(scope.app,id,strlen(id));
    scope.quota=SAVE_MAX;
    active=true;
    return true;
}

static int access_slot(const char *name,SaveBytes *input,uint64_t limit,uint8_t **out,size_t *length){
    if(!active||strncmp(name,"save:",5)||name[5]<'0'||name[5]>'3'||name[6]) return EACCES;
    unsigned first=2u*(unsigned)(name[5]-'0');
    SaveScope key=scope;
    key.app[31]=(uint8_t)name[5];
    SaveBytes pair[2]={{0}};
    size_t sizes[BANKS]={0};
    int err=0;
    for(unsigned i=0;i<BANKS;i++){
        bool wanted=i==first||i==first+1;
        if(!wanted&&!input) continue;
        err=bank_read(i,wanted?&pair[i-first]:NULL,&sizes[i]);
        if(err) goto done;
    }
    SaveView best;
    SaveResult r=save_select(&key,pair[0],pair[1],&best);
    if(watch_poll()){err=EINTR;goto done;}
    bool empty=!pair[0].data&&!pair[1].data;
    if(!empty&&r!=SAVE_OK){err=EIO;goto done;}
    if(!empty&&best.schema!=1){err=EIO;goto done;}
    if(!input){
        if(empty){err=ENOENT;goto done;}
        if(best.payload.size>limit){err=EFBIG;goto done;}
        *length=best.payload.size;
        *out=malloc(*length?*length:1);
        if(!*out){err=ENOMEM;goto done;}
        memcpy(*out,best.payload.data,*length);
    }else{
        size_t n=input->size+SAVE_HEADER;
        if(best.generation==UINT64_MAX){err=EOVERFLOW;goto done;}
        unsigned target=first;
        if(pair[0].size>=SAVE_HEADER&&best.payload.data==pair[0].data+SAVE_HEADER) target++;
        // Charge the larger retained generation per slot. The same quota
        // is reserved for its sibling, plus one full staging record.
        sizes[target]=n;
        size_t reserved=0;
        for(unsigned i=0;i<BANKS;i+=2)
            reserved+=sizes[i]>sizes[i+1]?sizes[i]:sizes[i+1];
        if(reserved>APP_QUOTA){err=ENOSPC;goto done;}
        uint8_t *buf=malloc(n);
        if(!buf){err=ENOMEM;goto done;}
        SaveView next={*input,best.generation+1,1};
        if(save_encode(&key,next,buf,n)!=SAVE_OK) err=EINVAL;
        else if(watch_poll()) err=EINTR;
        else err=bank_replace(target,(SaveBytes){buf,n});
        free(buf);
    }
done:
    for(unsigned i=0;i<2;i++) free((void *)pair[i].data);
    return err;
}

int store_load(const char *slot,uint64_t limit,uint8_t **data,size_t *size){
    return access_slot(slot,NULL,limit,data,size);
}
int store_put(const char *slot,const uint8_t *data,size_t size){
    if(size>SAVE_MAX-SAVE_HEADER) return EFBIG;
    SaveBytes input={data,size};
    return access_slot(slot,&input,0,NULL,NULL);
}

#ifndef _WIN32
#include "storage/linux.inc"
#elif defined(SUNLESS_WIN_CHECK)
int banks_open(const char *p,const char *d){(void)p;(void)d;return EACCES;}
void banks_close(void){}
int bank_read(unsigned i,SaveBytes *b,size_t *n){(void)i;(void)b;(void)n;return EACCES;}
int bank_replace(unsigned i,SaveBytes b){(void)i;(void)b;return EACCES;}
#endif
