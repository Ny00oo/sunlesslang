#include "store.h"

static HANDLE save_dir,save_lock;
static wchar_t *bank_names[]={L"0a",L"0b",L"1a",L"1b",L"2a",L"2b",L"3a",L"3b"};

void banks_close(void){
    if(save_lock) CloseHandle(save_lock);
    save_lock=NULL;
    if(save_dir) CloseHandle(save_dir);
    save_dir=NULL;
}

int banks_open(const char *root,const char *directory){
    HANDLE parent=grant(root);
    if(!parent) return EACCES;
    wchar_t *name=wide(directory);
    int err=name?child(parent,name,HOST_APP,&save_dir):EINVAL;
    free(name);
    CloseHandle(parent);
    if(err) return err;
    err=child(save_dir,L"lock",HOST_LOCK,&save_lock);
    if(err){banks_close();return err;}
    HANDLE stale=NULL;
    err=child(save_dir,L"pending",HOST_STALE,&stale);
    if(err==ENOENT) return 0;
    if(!err){
        BY_HANDLE_FILE_INFORMATION info;
        if(!GetFileInformationByHandle(stale,&info)||info.nNumberOfLinks!=1||!deletion(stale,TRUE))
            err=EACCES;
        CloseHandle(stale);
    }
    if(err) banks_close();
    return err;
}

int bank_read(unsigned index,SaveBytes *bytes,size_t *size){
    HANDLE h=NULL;
    int err=child(save_dir,bank_names[index],HOST_INPUT,&h);
    if(err) return err==ENOENT?0:err;
    BY_HANDLE_FILE_INFORMATION info;
    if(!GetFileInformationByHandle(h,&info)||info.nNumberOfLinks!=1) err=EACCES;
    else if(info.nFileSizeHigh||info.nFileSizeLow>SAVE_MAX) err=EFBIG;
    else *size=info.nFileSizeLow;
    if(!err&&bytes){
        uint8_t *p=malloc(*size?*size:1);
        *bytes=(SaveBytes){p,*size};
        if(!p) err=ENOMEM;
        for(size_t n=0;!err&&n<*size;){
            DWORD got=0,chunk=(DWORD)watch_chunk(*size-n);
            if(!watch_allow(chunk)){err=EINTR;break;}
            if(!ReadFile(h,p+n,chunk,&got,NULL)||!got) err=EIO;
            else if(!watch_charge(got)) err=EINTR;
            else n+=got;
        }
    }
    CloseHandle(h);
    return err;
}

int bank_replace(unsigned index,SaveBytes b){
    HANDLE h=NULL;
    int err=child(save_dir,L"pending",HOST_RENAME_TEMP,&h);
    if(err) return err;
    store_checkpoint("created");
    for(size_t n=0;!err&&n<b.size;){
        DWORD wrote=0,chunk=(DWORD)watch_chunk(b.size-n);
        if(!watch_allow(chunk)){err=EINTR;break;}
        if(!WriteFile(h,b.data+n,chunk,&wrote,NULL)||!wrote) err=EIO;
        else if(!watch_charge(wrote)) err=EINTR;
        else n+=wrote;
        if(n<b.size) store_checkpoint("partial");
    }
    if(!err&&!FlushFileBuffers(h)) err=EIO;
    if(!err) store_checkpoint("flushed");
    if(!err&&watch_poll()) err=EINTR;
    if(!err){
        ULONG bytes=2*sizeof(wchar_t),len=sizeof(FILE_RENAME_INFO)+bytes;
        FILE_RENAME_INFO *info=calloc(1,len);
        if(!info) err=ENOMEM;
        else{
            info->ReplaceIfExists=TRUE;
            info->RootDirectory=save_dir;
            info->FileNameLength=bytes;
            memcpy(info->FileName,bank_names[index],bytes);
            IO_STATUS_BLOCK io;
            NTSTATUS status=NtSetInformationFile(h,&io,info,len,FileRenameInformation);
            if(status<0) err=file_error(RtlNtStatusToDosError(status));
            free(info);
        }
    }
    if(err) deletion(h,TRUE);
    else store_checkpoint("published");
    CloseHandle(h);
    return err;
}
