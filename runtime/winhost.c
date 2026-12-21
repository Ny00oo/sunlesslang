#include "winhost.h"
#ifdef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include "winname.h"
#ifdef SUNLESS_WIN_CHECK
#include "wincheck.h"
#else
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
#include <bcrypt.h>
#include <io.h>
#endif

// Keep Windows headers (including their opcode-like macros) out of the VM.
static HANDLE input_root,output_root;

static wchar_t *wide(const char *text){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,NULL,0);
    if(!n) return NULL;
    wchar_t *w=malloc((size_t)n*sizeof *w);
    if(w&&!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,w,n)){
        free(w);
        return NULL;
    }
    return w;
}

static char *utf8(const wchar_t *w){
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w,-1,NULL,0,NULL,NULL);
    if(!n) return NULL;
    char *s=malloc((size_t)n);
    if(s&&!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,w,-1,s,n,NULL,NULL)){
        free(s);
        return NULL;
    }
    return s;
}

int wmain(int argc,wchar_t **args){
    char **argv=calloc((size_t)argc+1,sizeof *argv);
    if(!argv) return 2;
    int i=0;
    while(i<argc&&(argv[i]=utf8(args[i]))!=NULL) i++;
    int result=2;
    if(i==argc&&_setmode(_fileno(stdout),_O_BINARY)!=-1&&
       _setmode(_fileno(stderr),_O_BINARY)!=-1)
        result=sunless_main(argc,argv);
    while(i) free(argv[--i]);
    free(argv);
    if(input_root) CloseHandle(input_root);
    if(output_root) CloseHandle(output_root);
    return result;
}

FILE *win_module(const char *path,const char *mode){
    wchar_t *w=wide(path);
    if(!w) return NULL;
    FILE *f=_wfopen(w,mode[0]=='r'?L"rb":L"wbx");
    free(w);
    return f;
}

// CNG keeps the Windows runtime independent of OpenSSL DLLs.
bool win_sha256(unsigned char *bytes,size_t n,unsigned char *digest){
    BCRYPT_ALG_HANDLE alg=NULL;
    BCRYPT_HASH_HANDLE hash=NULL;
    if(n>UINT32_MAX) return false;
    bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,NULL,0)>=0&&
        BCryptCreateHash(alg,&hash,NULL,0,NULL,0,0)>=0&&
        BCryptHashData(hash,bytes,(ULONG)n,0)>=0&&
        BCryptFinishHash(hash,digest,32,0)>=0;
    if(hash) BCryptDestroyHash(hash);
    if(alg) BCryptCloseAlgorithmProvider(alg,0);
    return ok;
}

// The standalone console build must not interpret text as graphics or write key files.
#if !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY)
#define SUNLESS_HAS_GDI
static HWND gfx_hwnd = NULL;
static HDC gfx_mem = NULL;
static HBITMAP gfx_bmp = NULL;
static HGDIOBJ gfx_old = NULL;
static COLORREF gfx_color = RGB(70, 230, 130);
static HANDLE gfx_key = INVALID_HANDLE_VALUE;
static char last_key = 'R';

static void gfx_cleanup(void) {
    if (gfx_key != INVALID_HANDLE_VALUE) CloseHandle(gfx_key);
    if (gfx_old) SelectObject(gfx_mem, gfx_old);
    if (gfx_bmp) DeleteObject(gfx_bmp);
    if (gfx_mem) DeleteDC(gfx_mem);
    if (gfx_hwnd) DestroyWindow(gfx_hwnd);
}

static LRESULT CALLBACK gfx_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_DESTROY) { gfx_hwnd = NULL; PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static bool ensure_gfx(void) {
    if (!gfx_hwnd) {
        static bool started;
        if (started || atexit(gfx_cleanup)) return false;
        started = true;
        WNDCLASSW wc = {0};
        wc.lpfnWndProc = gfx_wndproc;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.lpszClassName = L"SunlessGfxClass";
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        RegisterClassW(&wc);
        RECT wr = {0, 0, 600, 400};
        AdjustWindowRect(&wr, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
        gfx_hwnd = CreateWindowExW(0, L"SunlessGfxClass", L"Sunless Engine 2D (Nyilak / WASD, ESC: kilepes)",
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
            CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top, NULL, NULL, wc.hInstance, NULL);
        if (!gfx_hwnd) return false;
        HDC hdc = GetDC(gfx_hwnd);
        if (!hdc) return false;
        gfx_mem = CreateCompatibleDC(hdc);
        gfx_bmp = CreateCompatibleBitmap(hdc, 600, 400);
        gfx_old = SelectObject(gfx_mem, gfx_bmp);
        ReleaseDC(gfx_hwnd, hdc);
    }
    return gfx_old != NULL;
}

static bool win_gfx_cmd(const char *s, size_t n, bool *handled) {
    *handled = true;
    if (n == 7 && strncmp(s, "GFX_CLS", 7) == 0) {
        if (!ensure_gfx()) return false;
        HBRUSH bg = CreateSolidBrush(RGB(18, 22, 34));
        RECT full = {0, 0, 600, 400};
        if (!bg) return false;
        bool filled = FillRect(gfx_mem, &full, bg) != 0;
        DeleteObject(bg);
        return filled;
    }
    if (n == 9 && strncmp(s, "GFX_COL:", 8) == 0) {
        if (!ensure_gfx()) return false;
        if (s[8] == 'G') gfx_color = RGB(70, 230, 130);
        else if (s[8] == 'R') gfx_color = RGB(240, 75, 85);
        else if (s[8] == 'Y') gfx_color = RGB(255, 210, 60);
        else gfx_color = RGB(120, 180, 255);
        return true;
    }
    if (n >= 9 && strncmp(s, "GFX_BOX:", 8) == 0) {
        if (!ensure_gfx()) return false;
        int gx = 0, gy = 0;
        char extra;
        if (sscanf(s + 8, "%3d:%3d%c", &gx, &gy, &extra) != 2 ||
            gx < 0 || gx >= 30 || gy < 0 || gy >= 20) return false;
        HBRUSH br = CreateSolidBrush(gfx_color);
        if (!br) return false;
        RECT r = {gx * 20 + 1, gy * 20 + 1, gx * 20 + 19, gy * 20 + 19};
        bool filled = FillRect(gfx_mem, &r, br) != 0;
        DeleteObject(br);
        return filled;
    }
    if (n == 8 && strncmp(s, "GFX_SHOW", 8) == 0) {
        if (!ensure_gfx()) return false;
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { gfx_hwnd = NULL; return false; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!gfx_hwnd || (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) {
            if (gfx_hwnd) { DestroyWindow(gfx_hwnd); gfx_hwnd = NULL; }
            return false;
        }
        if ((GetAsyncKeyState(VK_UP) & 0x8000) || (GetAsyncKeyState('W') & 0x8000)) last_key = 'U';
        if ((GetAsyncKeyState(VK_DOWN) & 0x8000) || (GetAsyncKeyState('S') & 0x8000)) last_key = 'D';
        if ((GetAsyncKeyState(VK_LEFT) & 0x8000) || (GetAsyncKeyState('A') & 0x8000)) last_key = 'L';
        if ((GetAsyncKeyState(VK_RIGHT) & 0x8000) || (GetAsyncKeyState('D') & 0x8000)) last_key = 'R';

        HDC hdc = GetDC(gfx_hwnd);
        if (!hdc) return false;
        BOOL shown = BitBlt(hdc, 0, 0, 600, 400, gfx_mem, 0, 0, SRCCOPY);
        ReleaseDC(gfx_hwnd, hdc);
        if (!shown) return false;

        // Only update the file we created, never reopen a path between frames.
        static bool attempted;
        if (!attempted) {
            attempted = true;
            gfx_key = CreateFileW(L".sunless_key", GENERIC_WRITE, FILE_SHARE_READ,
                                  NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        }
        if (gfx_key != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            LARGE_INTEGER start = {0};
            if (!SetFilePointerEx(gfx_key, start, NULL, FILE_BEGIN) ||
                !WriteFile(gfx_key, &last_key, 1, &written, NULL) || written != 1) return false;
        }
        Sleep(90);
        return true;
    }
    *handled = false;
    return true;
}

#endif

bool win_console(const char *s,size_t n){
#ifdef SUNLESS_HAS_GDI
    if (n >= 4 && !memcmp(s, "GFX_", 4)) {
        bool handled;
        bool ok = win_gfx_cmd(s, n, &handled);
        if (handled) return ok;
    }
#endif
    HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    // Pipes and files get the original bytes, including bare LF.
    if(!GetConsoleMode(h,&mode))
        return fwrite(s,1,n,stdout)==n&&fflush(stdout)==0&&!ferror(stdout);
    if(fflush(stdout)) return false;
    wchar_t *w=wide(s);
    if(!w) return false;
    size_t left=wcslen(w),pos=0;
    while(left){
        DWORD chunk=left>8192?8192:(DWORD)left,done=0;
        if(chunk<left&&w[pos+chunk-1]>=0xd800&&w[pos+chunk-1]<=0xdbff) chunk--;
        if(!WriteConsoleW(h,w+pos,chunk,&done,NULL)||!done) break;
        pos+=done;
        left-=done;
    }
    free(w);
    if(left) errno=EIO;
    return !left;
}

static int file_error(DWORD code){
    switch(code){
    case ERROR_FILE_NOT_FOUND:case ERROR_PATH_NOT_FOUND:return ENOENT;
    case ERROR_ALREADY_EXISTS:case ERROR_FILE_EXISTS:return EEXIST;
    case ERROR_SHARING_VIOLATION:case ERROR_ACCESS_DENIED:return EACCES;
    case ERROR_DISK_FULL:return ENOSPC;
    case ERROR_NOT_ENOUGH_MEMORY:return ENOMEM;
    default:return EIO;
    }
}

static bool disk_object(HANDLE h,bool directory){
    BY_HANDLE_FILE_INFORMATION info;
    if(GetFileType(h)!=FILE_TYPE_DISK||!GetFileInformationByHandle(h,&info)) return false;
    return !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
        !!(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==directory;
}

enum Action { HOST_DIR, HOST_INPUT, HOST_TEMP };
static int child(HANDLE parent,wchar_t *leaf,enum Action action,HANDLE *out){
    if(!component(leaf)) return EACCES;
    USHORT bytes=(USHORT)(wcslen(leaf)*sizeof *leaf);
    UNICODE_STRING name={bytes,bytes,leaf};
    OBJECT_ATTRIBUTES attr={.Length=sizeof attr,.RootDirectory=parent,.ObjectName=&name,.Attributes=OBJ_CASE_INSENSITIVE};
    IO_STATUS_BLOCK io;
    bool dir=action==HOST_DIR,create=action==HOST_TEMP;
    ULONG access=FILE_READ_ATTRIBUTES|SYNCHRONIZE|
        (dir?FILE_TRAVERSE:create?(FILE_WRITE_DATA|DELETE):FILE_READ_DATA);
    ULONG share=create?0:(FILE_SHARE_READ|FILE_SHARE_WRITE);
    HANDLE h=NULL;
    NTSTATUS status=NtCreateFile(&h,access,&attr,&io,NULL,FILE_ATTRIBUTE_NORMAL,share,
        create?FILE_CREATE:FILE_OPEN,FILE_OPEN_REPARSE_POINT|FILE_SYNCHRONOUS_IO_NONALERT|
        (dir?FILE_DIRECTORY_FILE:FILE_NON_DIRECTORY_FILE),NULL,0);
    if(status<0) return file_error(RtlNtStatusToDosError(status));
    if(!disk_object(h,dir)){
        CloseHandle(h);
        return EACCES;
    }
    *out=h;
    return 0;
}

// Consume an owned handle. Each next directory is opened relative to its
// pinned parent, without following reparse points or allowing delete sharing.
static HANDLE descend(HANDLE parent,wchar_t *path,wchar_t separator){
    while(parent&&*path){
        wchar_t *end=wcschr(path,separator);
        if(end) *end=0;
        HANDLE next=NULL;
        int err=child(parent,path,HOST_DIR,&next);
        CloseHandle(parent);
        if(err) return NULL;
        parent=next;
        if(!end) break;
        path=end+1;
    }
    return parent;
}

static HANDLE grant(const char *path){
    wchar_t *w=wide(path);
    if(!w||!*w){free(w);return NULL;}
    DWORD length=GetFullPathNameW(w,0,NULL,NULL);
    wchar_t *full=length&&length<=32768?calloc(length,sizeof *full):NULL;
    DWORD n=full?GetFullPathNameW(w,length,full,NULL):0;
    free(w);
    HANDLE h=NULL;
    if(n>=3&&n<length&&full[1]==L':'&&full[2]==L'\\'&&
       ((full[0]>=L'A'&&full[0]<=L'Z')||(full[0]>=L'a'&&full[0]<=L'z'))){
        wchar_t drive[]={full[0],L':',L'\\',0};
        UINT kind=GetDriveTypeW(drive);
        if(kind==DRIVE_FIXED||kind==DRIVE_REMOVABLE){
            h=CreateFileW(drive,FILE_TRAVERSE|FILE_READ_ATTRIBUTES|SYNCHRONIZE,
                FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
            if(h==INVALID_HANDLE_VALUE) h=NULL;
            if(h&&!disk_object(h,true)){CloseHandle(h);h=NULL;}
            h=descend(h,full+3,L'\\');
        }
    }
    free(full);
    return h;
}

bool grant_read(const char *path){return !input_root&&(input_root=grant(path))!=NULL;}
bool grant_write(const char *path){return !output_root&&(output_root=grant(path))!=NULL;}
bool read_allowed(void){return input_root!=NULL;}
bool write_allowed(void){return output_root!=NULL;}

static int parent_of(HANDLE root,wchar_t *path,HANDLE *parent,wchar_t **leaf){
    if(!root) return EACCES;
    wchar_t *slash=wcsrchr(path,L'/');
    *leaf=slash?slash+1:path;
    if(!component(*leaf)) return EACCES;
    HANDLE proc=GetCurrentProcess(),copy=NULL;
    if(!DuplicateHandle(proc,root,proc,&copy,0,FALSE,DUPLICATE_SAME_ACCESS)) return EIO;
    if(slash){
        *slash=0;
        copy=descend(copy,path,L'/');
    }
    *parent=copy;
    return copy?0:EACCES;
}

int win_open(const char *path,void **out){
    wchar_t *name=wide(path),*leaf;
    if(!name) return EINVAL;
    HANDLE parent;
    int err=parent_of(input_root,name,&parent,&leaf);
    if(!err){
        err=child(parent,leaf,HOST_INPUT,out);
        CloseHandle(parent);
    }
    free(name);
    return err;
}

void win_close(void *fd){CloseHandle(fd);}

int win_info(void *fd,uint64_t *size,int64_t *sec,int64_t *nsec){
    LARGE_INTEGER length;
    FILETIME modified;
    if(!GetFileSizeEx(fd,&length)||!GetFileTime(fd,NULL,NULL,&modified))
        return file_error(GetLastError());
    if(length.QuadPart<0) return EFBIG;
    *size=(uint64_t)length.QuadPart;
    uint64_t ticks=((uint64_t)modified.dwHighDateTime<<32)|modified.dwLowDateTime;
    *sec=(int64_t)(ticks/10000000);
    *nsec=(int64_t)(ticks%10000000)*100;
    return 0;
}

// The VM is single-threaded. Each open owns its synchronous file pointer.
int win_read(void *fd,unsigned char *buf,size_t n,bool range,uint64_t offset){
    LARGE_INTEGER pos;
    pos.QuadPart=(int64_t)offset;
    DWORD got=0;
    if((range&&!SetFilePointerEx(fd,pos,NULL,FILE_BEGIN))||
       !ReadFile(fd,buf,(DWORD)n,&got,NULL)){
        errno=file_error(GetLastError());
        return -1;
    }
    return (int)got;
}

// Rename relative to the same pinned directory, with ReplaceIfExists false.
static int publish(HANDLE h,HANDLE parent,const wchar_t *leaf){
    size_t bytes=wcslen(leaf)*sizeof *leaf;
    ULONG len=(ULONG)(sizeof(FILE_RENAME_INFO)+bytes);
    FILE_RENAME_INFO *info=calloc(1,len);
    if(!info) return ENOMEM;
    info->RootDirectory=parent;
    info->FileNameLength=(DWORD)bytes;
    memcpy(info->FileName,leaf,bytes);
    IO_STATUS_BLOCK io;
    NTSTATUS status=NtSetInformationFile(h,&io,info,len,FileRenameInformation);
    free(info);
    return status<0?file_error(RtlNtStatusToDosError(status)):0;
}

int win_write(const char *path,const unsigned char *data,size_t size){
    wchar_t *name=wide(path),*leaf;
    if(!name) return EINVAL;
    HANDLE parent=NULL,h=NULL;
    int err=parent_of(output_root,name,&parent,&leaf);
    unsigned char random[16];
    if(!err&&BCryptGenRandom(NULL,random,sizeof random,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)
        err=EIO;
    if(!err){
        wchar_t tmp[37]=L".sl-";
        for(size_t i=0;i<32;i++)
            tmp[4+i]=L"0123456789abcdef"[(random[i/2]>>(i%2*4))&15];
        err=child(parent,tmp,HOST_TEMP,&h);
    }
    for(size_t n=0;!err&&n<size;){
        DWORD written=0;
        if(!WriteFile(h,data+n,(DWORD)(size-n),&written,NULL)) err=file_error(GetLastError());
        else if(!written) err=EIO;
        else n+=written;
    }
    if(!err&&!FlushFileBuffers(h)) err=file_error(GetLastError());
    if(!err) err=publish(h,parent,leaf);
    if(h){
        if(err){
            FILE_DISPOSITION_INFO remove={TRUE};
            if(!SetFileInformationByHandle(h,FileDispositionInfo,&remove,sizeof remove)) err=EIO;
        }
        CloseHandle(h);
    }
    if(parent) CloseHandle(parent);
    free(name);
    return err;
}
#endif

#if defined(_WIN32) && defined(SUNLESS_CLI)
#include "../tools/cli/cli_host.inc"
#endif
