#pragma once
#include "boot.h"

/* Fixed little-endian v1 format. One trusted writer, no shared file offsets.
   Each profile/application pair owns two disjoint slots. */
enum { SECTOR=512, QUOTA=8*1024*1024, SLOT=1+QUOTA/SECTOR,
       VOLUME=1+8*SLOT, FILE_LIMIT=8, SAVE_MAGIC=0x31465353 };
enum { READ_BLOCK, WRITE_BLOCK, SYNC_BLOCK };
typedef bool (*BlockIO)(void *,unsigned,U32,Byte *);
typedef struct { BlockIO io; void *ctx; unsigned profile,app; } Store;
typedef struct { char name[32]; U32 size; } Entry;
typedef struct {
    U32 magic,scope;
    U64 generation;
    U32 bytes,count;
    Entry files[FILE_LIMIT];
    Byte padding[196];
    U32 check;
} Directory;
_Static_assert(sizeof(Directory)==SECTOR && offsetof(Directory,check)==508,"save layout");
typedef enum { FS_OK, MISSING, EXISTS, DENIED, FULL, MEDIA, DAMAGED } Result;
typedef enum { CREATE_ONLY, REPLACE_FILE, REMOVE_FILE } Change;

static inline U32 fingerprint(U32 hash,const Byte *p,unsigned n){
    while(n--) hash=(hash^*p++)*16777619u;
    return hash;
}
static inline bool filename(const char *p){
    if(!p || *p=='.') return false;
    for(unsigned i=0;i<32;i++){
        unsigned c=(Byte)p[i];
        if(!c) return i!=0;
        if(!((c>='a' && c<='z') || (c>='A' && c<='Z') ||
             (c>='0' && c<='9') || c=='_' || c=='-' || c=='.')) return false;
    }
    return false;
}
static inline bool same_name(const char *a,const char *b){
    for(unsigned i=0;i<32;i++){
        if(a[i]!=b[i]) return false;
        if(!a[i]) return true;
    }
    return false;
}
static inline bool directory_ok(const Directory *d,unsigned scope){
    if(d->magic!=SAVE_MAGIC || d->scope!=scope || !d->generation ||
       d->count>FILE_LIMIT || d->bytes>QUOTA) return false;
    U32 sum=0;
    for(unsigned i=0;i<d->count;i++){
        const Entry *e=d->files+i;
        if(!filename(e->name) || e->size>QUOTA-sum) return false;
        for(unsigned j=0;j<i;j++) if(same_name(d->files[j].name,e->name)) return false;
        sum+=e->size;
    }
    return sum==d->bytes;
}
static inline U32 minimum(U32 a,U32 b){return a<b?a:b;}
static inline Result validate_slot(Store s,unsigned scope,U32 base,Directory *d){
    if(!s.io(s.ctx,READ_BLOCK,base,(Byte *)d)) return MEDIA;
    if(!directory_ok(d,scope)) return DAMAGED;
    U32 hash=fingerprint(2166136261u,(Byte *)d,508);
    Byte buf[SECTOR];
    for(U32 pos=0;pos<d->bytes;pos+=SECTOR){
        if(!s.io(s.ctx,READ_BLOCK,base+1+pos/SECTOR,buf)) return MEDIA;
        hash=fingerprint(hash,buf,minimum(SECTOR,d->bytes-pos));
    }
    return hash==d->check?FS_OK:DAMAGED;
}
static inline Result mount_store(Store s,unsigned profile,unsigned app,Directory *d,U32 *base){
    if(profile>1 || app>1 || profile!=s.profile || app!=s.app) return DENIED;
    unsigned scope=profile*2+app;
    U32 start=1+scope*2*SLOT;
    Directory other;
    Result a=validate_slot(s,scope,start,d),b=validate_slot(s,scope,start+SLOT,&other);
    if(a==MEDIA || b==MEDIA) return MEDIA;
    if(a && b) return DAMAGED;
    if(!a && !b && d->generation==other.generation) return DAMAGED;
    *base=start;
    if(a || (!b && other.generation>d->generation)){
        for(unsigned i=0;i<SECTOR;i++) ((Byte *)d)[i]=((Byte *)&other)[i];
        *base+=SLOT;
    }
    return FS_OK;
}
static inline Result load_file(Store s,unsigned profile,unsigned app,const char *name,
                               Byte *dst,U32 capacity,U32 *length){
    if(!filename(name) || !length || (!dst && capacity)) return DENIED;
    Directory d;
    U32 base,offset=0;
    Result r=mount_store(s,profile,app,&d,&base);
    if(r) return r;
    for(unsigned i=0;i<d.count;i++){
        U32 size=d.files[i].size;
        if(!same_name(d.files[i].name,name)){offset+=size;continue;}
        if(size>capacity) return FULL;
        Byte block[SECTOR];
        for(U32 j=0;j<size;){
            if(!s.io(s.ctx,READ_BLOCK,base+1+offset/SECTOR,block)) return MEDIA;
            U32 n=minimum(size-j,SECTOR-offset%SECTOR);
            for(unsigned k=0;k<n;k++) dst[j+k]=block[offset%SECTOR+k];
            offset+=n; j+=n;
        }
        *length=size;
        return FS_OK;
    }
    return MISSING;
}
static inline Result file_transaction(Store s,unsigned profile,unsigned app,const char *name,
                                 const Byte *data,U32 size,Change op,const char *destination){
    if(size>QUOTA) return FULL;
    if(!filename(name) || (size && !data) || (unsigned)op>REMOVE_FILE ||
       (op==REMOVE_FILE && size)) return DENIED;
    Directory d;
    U32 base;
    Result r=mount_store(s,profile,app,&d,&base);
    if(r) return r;
    U32 offset=0,skip=0,index=0;
    while(index<d.count && !same_name(d.files[index].name,name))
        offset+=d.files[index++].size;
    U32 copy_from=0;
    if(destination){
        if(op==REMOVE_FILE || size || !filename(destination)) return DENIED;
        if(index==d.count) return MISSING;
        for(unsigned i=0;i<d.count;i++)
            if(same_name(d.files[i].name,destination)) return EXISTS;
        /* Rename leaves payload offsets unchanged. Copy streams the source
           extent into the appended entry without an unbounded allocation. */
        if(op==CREATE_ONLY){
            if(d.count==FILE_LIMIT) return FULL;
            copy_from=offset;
            size=d.files[index].size;
            offset=d.bytes;
            index=d.count++;
        }
        name=destination;
    }else if(index<d.count){
        if(op==CREATE_ONLY) return EXISTS;
        skip=d.files[index].size;
    }else{
        if(op!=CREATE_ONLY) return MISSING;
        if(d.count==FILE_LIMIT) return FULL;
        d.count++;
    }
    if(size>QUOTA-(d.bytes-skip) || d.generation==UINT64_MAX) return FULL;
    d.bytes=d.bytes-skip+size;
    d.generation++;
    if(op==REMOVE_FILE){
        d.count--;
        for(unsigned i=index;i<d.count;i++)
            for(unsigned j=0;j<sizeof(Entry);j++) ((Byte *)&d.files[i])[j]=((Byte *)&d.files[i+1])[j];
        for(unsigned j=0;j<sizeof(Entry);j++) ((Byte *)&d.files[d.count])[j]=0;
    }else{
        unsigned j=0;
        while(name[j]){d.files[index].name[j]=name[j];j++;}
        while(j<32) d.files[index].name[j++]=0;
        if(!destination || op==CREATE_ONLY) d.files[index].size=size;
    }
    U32 target=base==1+d.scope*2*SLOT?base+SLOT:base-SLOT;
    Byte in[SECTOR],out[SECTOR];
    U32 cached=0;
    d.check=fingerprint(2166136261u,(Byte *)&d,508);
    for(U32 pos=0;pos<d.bytes;pos+=SECTOR){
        unsigned n=minimum(SECTOR,d.bytes-pos);
        for(unsigned j=0;j<SECTOR;j++){
            U32 at=pos+j;
            if(j>=n){out[j]=0;continue;}
            U32 src=at<offset?at:at-size+skip;
            if(at>=offset && at<offset+size){
                if(!destination){out[j]=data[at-offset];continue;}
                src=copy_from+at-offset;
            }
            U32 sector=base+1+src/SECTOR;
            if(cached!=sector){
                if(!s.io(s.ctx,READ_BLOCK,sector,in)) return MEDIA;
                cached=sector;
            }
            out[j]=in[src%SECTOR];
        }
        d.check=fingerprint(d.check,out,n);
        if(!s.io(s.ctx,WRITE_BLOCK,target+1+pos/SECTOR,out)) return MEDIA;
    }
    /* A directory is the commit record. Never touch the current generation. */
    if(!s.io(s.ctx,SYNC_BLOCK,0,NULL)) return MEDIA;
#ifdef INTERRUPT_SAVE
    logline("SAVE INTERRUPTED");
    for(;;) __asm__ volatile("cli; hlt");
#endif
    if(!s.io(s.ctx,WRITE_BLOCK,target,(Byte *)&d) || !s.io(s.ctx,SYNC_BLOCK,0,NULL)) return MEDIA;
    return FS_OK;
}

static inline Result change_file(Store s,unsigned profile,unsigned app,const char *name,
                                 const Byte *data,U32 size,Change op){
    return file_transaction(s,profile,app,name,data,size,op,NULL);
}
static inline Result rename_file(Store s,unsigned profile,unsigned app,const char *name,const char *to){
    if(!to) return DENIED;
    return file_transaction(s,profile,app,name,NULL,0,REPLACE_FILE,to);
}
static inline Result copy_file(Store s,unsigned profile,unsigned app,const char *name,const char *to){
    if(!to) return DENIED;
    return file_transaction(s,profile,app,name,NULL,0,CREATE_ONLY,to);
}
