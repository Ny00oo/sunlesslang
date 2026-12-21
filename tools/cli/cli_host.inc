// Included by winhost.c so only this translation unit needs Windows headers.
#include "cli_host.h"
#include "resource.h"

const unsigned char *cli_driver(size_t *length){
    HRSRC resource=FindResourceW(NULL,MAKEINTRESOURCEW(SUNLESS_DRIVER_SLB),MAKEINTRESOURCEW(10));
    if(!resource) return NULL;
    *length=SizeofResource(NULL,resource);
    HGLOBAL data=LoadResource(NULL,resource);
    return data?LockResource(data):NULL;
}

static void drop_cli_grants(void){
    if(input_root) CloseHandle(input_root);
    if(output_root) CloseHandle(output_root);
    input_root=output_root=NULL;
}

// Use two distinct, exclusively created directories below the host temp root.
static char *work_directory(void){
    wchar_t path[4096];
    DWORD n=GetTempPathW(4096,path);
    if(!n||n>4096-48) return NULL;
    unsigned char random[16];
    if(BCryptGenRandom(NULL,random,sizeof random,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0) return NULL;
    memcpy(path+n,L"sunless-",8*sizeof *path);
    n+=8;
    for(size_t i=0;i<32;i++)
        path[n+i]=L"0123456789abcdef"[(random[i/2]>>(4*(i%2)))&15];
    path[n+32]=0;
    char *result=utf8(path);
    if(!result||!CreateDirectoryW(path,NULL)){
        free(result);
        return NULL;
    }
    return result;
}

static char *inside(const char *dir,const char *leaf){
    size_t n=strlen(dir),m=strlen(leaf);
    char *result=malloc(n+1+m+1);
    if(result){
        memcpy(result,dir,n);
        result[n]='\\';
        memcpy(result+n+1,leaf,m+1);
    }
    return result;
}

static bool clean_directory(char *dir,const char *leaf){
    if(!dir) return true;
    char *file=inside(dir,leaf);
    wchar_t *path=file?wide(file):NULL,*folder=wide(dir);
    bool ok=path&&(DeleteFileW(path)||GetLastError()==ERROR_FILE_NOT_FOUND);
    if(!folder||!RemoveDirectoryW(folder)) ok=false;
    free(path);
    free(folder);
    free(file);
    free(dir);
    return ok;
}

bool cli_start(CliWork *work){
    work->saved_read=input_root;
    work->saved_write=output_root;
    input_root=output_root=NULL;
    work->src=work_directory();
    work->dst=work_directory();
    if(!work->src||!work->dst) return false;
    work->module=inside(work->dst,"output.slb");
    return work->module&&grant_read(".")&&grant_write(work->src);
}

bool cli_grant_compiler(CliWork *work){
    drop_cli_grants();
    return grant_read(work->src)&&grant_write(work->dst);
}

bool cli_grant_destination(void){
    drop_cli_grants();
    return grant_write(".");
}

bool cli_finish(CliWork *work){
    drop_cli_grants();
    input_root=work->saved_read;
    output_root=work->saved_write;
    free(work->module);
    bool a=clean_directory(work->src,"input");
    bool b=clean_directory(work->dst,"output.slb");
    return a&&b;
}
