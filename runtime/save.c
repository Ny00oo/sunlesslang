#include "storage/save.h"
#include "watchdog.h"
#include <string.h>

static void put(uint8_t *p, uint64_t v, unsigned n){
    for(unsigned i=0;i<n;i++,v>>=8) p[i]=(uint8_t)v;
}

static uint64_t get(const uint8_t *p, unsigned n){
    uint64_t v=0;
    while(n) v=(v<<8)|p[--n];
    return v;
}

/* CRC-32/ISO-HDLC over header and payload except the checksum itself. */
static int checksum(const uint8_t *p, size_t n, uint32_t *value){
    uint32_t c=UINT32_MAX;
    for(size_t i=0;i<n;i++){
        if(i%WATCH_CHUNK==0&&watch_poll()) return 0;
        if(i>=56 && i<SAVE_HEADER) continue;
        c^=p[i];
        for(unsigned j=0;j<8;j++) c=(c>>1)^((c&1)?0xedb88320u:0);
    }
    *value=~c;
    return 1;
}

static int valid_scope(const SaveScope *s){
    static const uint8_t zero[32]={0};
    return s && memcmp(s->app,zero,sizeof zero)!=0;
}

SaveResult save_encode(const SaveScope *s, SaveView v, uint8_t *out, size_t capacity){
    size_t n=v.payload.size;
    if(!valid_scope(s)||!out||!v.generation||!v.schema||(n&&!v.payload.data))
        return SAVE_INVALID;
    if(n>SAVE_MAX-SAVE_HEADER||n+SAVE_HEADER>s->quota||n+SAVE_HEADER>capacity)
        return SAVE_LIMIT;
    memcpy(out,"SLSV",4);
    put(out+4,1,4);
    memcpy(out+8,s->app,32);
    put(out+40,v.generation,8);
    put(out+48,v.schema,4);
    put(out+52,n,4);
    if(n) memcpy(out+SAVE_HEADER,v.payload.data,n);
    uint32_t crc;
    if(!checksum(out,SAVE_HEADER+n,&crc)) return SAVE_CANCELLED;
    put(out+56,crc,4);
    return SAVE_OK;
}

static SaveResult inspect(const SaveScope *s, SaveBytes bytes, SaveView *v){
    const uint8_t *p=bytes.data;
    size_t n=bytes.size;
    if(!p||n<SAVE_HEADER) return SAVE_INVALID;
    if(n>SAVE_MAX||n>s->quota) return SAVE_LIMIT;
    if(memcmp(p,"SLSV",4)) return SAVE_INVALID;
    if(get(p+4,4)!=1) return SAVE_VERSION;
    if(get(p+52,4)!=n-SAVE_HEADER) return SAVE_INVALID;
    uint32_t crc;
    if(!checksum(p,n,&crc)) return SAVE_CANCELLED;
    if(get(p+56,4)!=crc) return SAVE_INVALID;
    if(memcmp(p+8,s->app,32)) return SAVE_FOREIGN;
    v->generation=get(p+40,8);
    v->schema=(uint32_t)get(p+48,4);
    v->payload=(SaveBytes){p+SAVE_HEADER,n-SAVE_HEADER};
    return v->generation&&v->schema?SAVE_OK:SAVE_INVALID;
}

SaveResult save_select(const SaveScope *s, SaveBytes a, SaveBytes b, SaveView *out){
    if(!out) return SAVE_INVALID;
    *out=(SaveView){0};
    if(!valid_scope(s)) return SAVE_INVALID;
    SaveView x,y;
    SaveResult r=inspect(s,a,&x), t=inspect(s,b,&y);
    /* Never silently roll back an unsupported format or cross app boundaries. */
    if(r!=SAVE_OK&&r!=SAVE_INVALID) return r;
    if(t!=SAVE_OK&&t!=SAVE_INVALID) return t;
    if(r!=SAVE_OK&&t!=SAVE_OK) return SAVE_INVALID;
    if(r==SAVE_OK&&t==SAVE_OK&&x.generation==y.generation&&
       (a.size!=b.size||memcmp(a.data,b.data,a.size))) return SAVE_CONFLICT;
    *out=(r==SAVE_OK&&(t!=SAVE_OK||x.generation>=y.generation))?x:y;
    return SAVE_OK;
}
