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
#include <mmsystem.h>
static HWND gfx_hwnd = NULL;
static HDC gfx_mem = NULL;
static HBITMAP gfx_bmp = NULL;
static HGDIOBJ gfx_old = NULL;
static COLORREF gfx_color = RGB(70, 230, 130);
static HANDLE gfx_key = INVALID_HANDLE_VALUE;
static char last_key = 'R';
static bool keys[256],escape_pressed,restart_pressed,closed;
static HANDLE frame_timer;
static LARGE_INTEGER frequency,previous;
static LONGLONG deadline,carry;

static bool supported_key(WPARAM key){
    return (key>=VK_LEFT&&key<=VK_DOWN)||key=='W'||key=='A'||key=='S'||
           key=='D'||key=='R'||key==VK_SPACE||key==VK_ESCAPE;
}

bool win_down(int key){
    return gfx_hwnd&&GetFocus()==gfx_hwnd&&supported_key((WPARAM)key)&&
           (keys[key]||(key==VK_ESCAPE&&escape_pressed)||
            (key=='R'&&restart_pressed));
}

static int mouse_x=-1,mouse_y=-1;
static bool mouse_left,mouse_right;
static void forget_mouse(void){
    mouse_x=mouse_y=-1;
    mouse_left=mouse_right=false;
}
int win_mouse_x(void){return gfx_hwnd&&GetFocus()==gfx_hwnd?mouse_x:-1;}
int win_mouse_y(void){return gfx_hwnd&&GetFocus()==gfx_hwnd?mouse_y:-1;}
bool win_button(int button){
    return win_mouse_x()>=0&&((button==1&&mouse_left)||(button==2&&mouse_right));
}

static void mouse_event_at(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    int x=(short)LOWORD(lp),y=(short)HIWORD(lp);
    if(GetFocus()!=hwnd||x<0||y<0||x>=600||y>=400){
        forget_mouse();
        return;
    }
    if(mouse_x<0){
        TRACKMOUSEEVENT track={sizeof track,TME_LEAVE,hwnd,0};
        if(!TrackMouseEvent(&track)) return;
    }
    mouse_x=x;
    mouse_y=y;
    mouse_left=msg==WM_LBUTTONDOWN||(msg!=WM_LBUTTONUP&&(wp&MK_LBUTTON));
    mouse_right=msg==WM_RBUTTONDOWN||(msg!=WM_RBUTTONUP&&(wp&MK_RBUTTON));
}

// Single voice. Only the worker touches WinMM and the persistent RIFF buffer.
// The VM posts one packed request, replacing any still-pending older effect.
enum { SAMPLE_RATE=16000, MAX_TONE_MS=1000, HEADER_SIZE=44 };
static HANDLE sound_event,sound_thread;
static volatile LONG pending_tone;

static void put_le(unsigned char *dst,unsigned value,int count){
    for(int i=0;i<count;i++) dst[i]=(unsigned char)(value>>(8*i));
}

static void synthesize(unsigned char *wave,int hz,int ms){
    int samples=ms*(SAMPLE_RATE/1000);
    memcpy(wave,"RIFF",4);
    put_le(wave+4,36+samples*2,4);
    memcpy(wave+8,"WAVEfmt ",8);
    put_le(wave+16,16,4);
    put_le(wave+20,1,2);
    put_le(wave+22,1,2);
    put_le(wave+24,SAMPLE_RATE,4);
    put_le(wave+28,SAMPLE_RATE*2,4);
    put_le(wave+32,2,2);
    put_le(wave+34,16,2);
    memcpy(wave+36,"data",4);
    put_le(wave+40,samples*2,4);
    // Triangle wave, with a 4 ms attack and release to avoid edge clicks.
    for(int i=0,phase=0;i<samples;i++,phase=(phase+hz)%SAMPLE_RATE){
        int level=2*abs(phase-SAMPLE_RATE/2)-SAMPLE_RATE/2;
        int ramp=i<samples-1-i?i:samples-1-i;
        if(ramp<64) level=level*ramp/64;
        put_le(wave+HEADER_SIZE+i*2,(unsigned)level,2);
    }
}

#ifdef SUNLESS_ENGINE_TEST
bool win_audio_test(void){
    // A 100 ms, 400 Hz tone has 1600 samples and 40 complete cycles.
    unsigned char wave[HEADER_SIZE+3200];
    synthesize(wave,400,100);
    if(memcmp(wave,"RIFF",4)||memcmp(wave+8,"WAVEfmt ",8)||
       memcmp(wave+36,"data",4)||wave[40]!=128||wave[41]!=12||
       wave[44]||wave[45]||wave[3242]||wave[3243]) return false;
    int crossings=0;
    for(int i=1;i<1600;i++){
        int offset=HEADER_SIZE+2*i;
        if((wave[offset+1]&128)&&!(wave[offset-1]&128)) crossings++;
    }
    return crossings==40;
}
#endif

static DWORD WINAPI sound_worker(void *arg){
    (void)arg;
    static unsigned char wave[HEADER_SIZE+SAMPLE_RATE*2];
    bool playing=false;
    while(WaitForSingleObject(sound_event,INFINITE)==WAIT_OBJECT_0){
        LONG command=InterlockedExchange(&pending_tone,0);
        if(command<0) break;
        if(!command) continue;
        // Never overwrite samples still owned by an asynchronous playback.
        if(playing&&!PlaySoundA(NULL,NULL,0)) continue;
        synthesize(wave,command>>16,command&65535);
        playing=PlaySoundA((LPCSTR)wave,NULL,SND_MEMORY|SND_ASYNC|SND_NODEFAULT)!=0;
    }
    if(playing) PlaySoundA(NULL,NULL,0);
    return 0;
}

bool win_tone(int hz,int ms){
    if(!gfx_hwnd||hz<40||hz>4000||ms<1||ms>MAX_TONE_MS) return false;
    if(!sound_thread){
        sound_event=CreateEventW(NULL,FALSE,FALSE,NULL);
        if(!sound_event) return false;
        sound_thread=CreateThread(NULL,0,sound_worker,NULL,0,NULL);
        if(!sound_thread){
            CloseHandle(sound_event);
            sound_event=NULL;
            return false;
        }
    }
    InterlockedExchange(&pending_tone,(hz<<16)|ms);
    return SetEvent(sound_event)!=0;
}

static void gfx_cleanup(void) {
    if(sound_thread){
        InterlockedExchange(&pending_tone,-1);
        SetEvent(sound_event);
        WaitForSingleObject(sound_thread,INFINITE);
        CloseHandle(sound_thread);
        CloseHandle(sound_event);
    }
    if (frame_timer) CloseHandle(frame_timer);
    if (gfx_key != INVALID_HANDLE_VALUE) CloseHandle(gfx_key);
    if (gfx_old) SelectObject(gfx_mem, gfx_old);
    if (gfx_bmp) DeleteObject(gfx_bmp);
    if (gfx_mem) DeleteDC(gfx_mem);
    if (gfx_hwnd) DestroyWindow(gfx_hwnd);
}

static LRESULT CALLBACK gfx_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_ERASEBKGND) return 1;
    switch(msg){
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP:
        mouse_event_at(hwnd,msg,wp,lp);
        return 0;
    case WM_MOUSELEAVE: case WM_CANCELMODE: case WM_CAPTURECHANGED:
        forget_mouse();
        break;
    }
    if (msg == WM_KILLFOCUS) {
        forget_mouse();
        memset(keys,0,sizeof keys);
        escape_pressed=restart_pressed=false;
    }
    if ((msg==WM_KEYDOWN||msg==WM_KEYUP)&&GetFocus()==hwnd&&supported_key(wp)){
        keys[wp]=msg==WM_KEYDOWN;
        if(wp==VK_ESCAPE&&keys[wp]) escape_pressed=true;
        if(wp=='R'&&keys[wp]) restart_pressed=true;
        return 0;
    }
    if (msg == WM_DESTROY) { closed=true; gfx_hwnd = NULL; PostQuitMessage(0); return 0; }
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

static bool pump_window(void){
    MSG msg;
    escape_pressed=restart_pressed=false;
    while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){
        if(msg.message==WM_QUIT){ closed=true; return false; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return gfx_hwnd!=NULL;
}

static bool present(void){
    HDC hdc=GetDC(gfx_hwnd);
    if(!hdc) return false;
    BOOL shown=BitBlt(hdc,0,0,600,400,gfx_mem,0,0,SRCCOPY);
    ReleaseDC(gfx_hwnd,hdc);
    return shown!=0;
}

bool win_rect(int x,int y,int w,int h,int rgb){
    if(!gfx_hwnd||!gfx_old||x<0||y<0||x>=600||y>=400||w<1||h<1||
       w>600-x||h>400-y||rgb<0||rgb>0xffffff) return false;
    RECT rect={x,y,x+w,y+h};
    HBRUSH brush=(HBRUSH)GetStockObject(DC_BRUSH);
    if(!brush||SetDCBrushColor(gfx_mem,RGB(rgb>>16,rgb>>8,rgb))==CLR_INVALID) return false;
    return FillRect(gfx_mem,&rect,brush)!=0;
}

bool win_sprite(int x,int y,int w,int h,uint64_t width,uint64_t height,
                const unsigned char *pixels,size_t length){
    if(!gfx_hwnd||!gfx_old||x<0||y<0||x>=600||y>=400||w<1||h<1||
       w>600-x||h>400-y||!pixels||!width||!height||
       width>(8u*1024u*1024u/4u)/height||length!=width*height*4) return false;

    // A negative bitmap height preserves the SLAS top row. AlphaBlend needs
    // premultiplied BGRA, while guest pixels are straight RGBA.
    BITMAPINFO info={0};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=(LONG)width;
    info.bmiHeader.biHeight=-(LONG)height;
    info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;
    info.bmiHeader.biCompression=BI_RGB;
    HDC src=CreateCompatibleDC(gfx_mem);
    if(!src) return false;
    void *bits=NULL;
    HBITMAP image=CreateDIBSection(gfx_mem,&info,DIB_RGB_COLORS,&bits,NULL,0);
    HGDIOBJ previous=image?SelectObject(src,image):NULL;
    bool ok=false;
    if(previous&&bits){
        unsigned char *dst=bits;
        for(size_t i=0;i<length;i+=4){
            unsigned a=pixels[i+3];
            dst[i]=(pixels[i+2]*a+127)/255;
            dst[i+1]=(pixels[i+1]*a+127)/255;
            dst[i+2]=(pixels[i]*a+127)/255;
            dst[i+3]=(unsigned char)a;
        }
        BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        ok=AlphaBlend(gfx_mem,x,y,w,h,src,0,0,(int)width,(int)height,blend)!=0;
    }
    if(previous) SelectObject(src,previous);
    DeleteDC(src);
    if(image) DeleteObject(image);
    return ok;
}

bool win_label(int x,int y,int rgb,const char *message){
    if(!gfx_hwnd||!gfx_old||x<0||x>=600||y<0||y>=400||
       rgb<0||rgb>0xffffff||!message||strlen(message)>8192) return false;
    if(!*message) return true;
    wchar_t *label=wide(message);
    if(!label) return false;
    int saved=SaveDC(gfx_mem);
    bool ok=saved&&SetBkMode(gfx_mem,TRANSPARENT)&&
            SetTextColor(gfx_mem,RGB(rgb>>16,rgb>>8,rgb))!=CLR_INVALID&&
            TextOutW(gfx_mem,x,y,label,(int)wcslen(label));
    if(saved&&!RestoreDC(gfx_mem,saved)) ok=false;
    free(label);
    return ok;
}

#ifdef SUNLESS_ENGINE_TEST
uint32_t win_pixel(int x,int y){return GetPixel(gfx_mem,x,y);}
#endif

// Present the completed frame and begin the next one. Absolute QPC deadlines
// include the guest's draw time. After a stall, skip missed deadlines.
int win_frame(void){
    if(closed) return 0;
    if(!ensure_gfx()) return -1;
    if(!frame_timer){
        if(!QueryPerformanceFrequency(&frequency)||frequency.QuadPart<60||
           !QueryPerformanceCounter(&previous)) return -1;
        deadline=previous.QuadPart;
        // CREATE_WAITABLE_TIMER_HIGH_RESOLUTION (Windows 10 1803+).
        frame_timer=CreateWaitableTimerExW(NULL,NULL,2,TIMER_MODIFY_STATE|SYNCHRONIZE);
        if(!frame_timer) frame_timer=CreateWaitableTimerW(NULL,FALSE,NULL);
        if(!frame_timer||!win_rect(0,0,600,400,0x121622)) return -1;
    }
    LONGLONG hz=frequency.QuadPart;
    deadline+=hz/60;
    LARGE_INTEGER now;
    for(;;){
        if(!QueryPerformanceCounter(&now)) return -1;
        LONGLONG left=deadline-now.QuadPart;
        if(left<=0) break;
        LARGE_INTEGER due;
        due.QuadPart=-(left*10000000/hz+1);
        if(!SetWaitableTimer(frame_timer,&due,0,NULL,NULL,FALSE)||
           WaitForSingleObject(frame_timer,INFINITE)!=WAIT_OBJECT_0) return -1;
    }
    if(!pump_window()) return 0;
    if(!present()||!QueryPerformanceCounter(&now)) return -1;
    if(now.QuadPart-deadline>=hz/60) deadline=now.QuadPart;
    LONGLONG ticks=now.QuadPart-previous.QuadPart;
    previous=now;
    if(ticks<0||ticks/hz>2147482) return -1;
    LONGLONG scaled=ticks*1000+carry;
    carry=scaled%hz;
    int dt=(int)(scaled/hz);
    return dt>0?dt:1;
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
        if(!pump_window()) return false;
        if(win_down(VK_ESCAPE)){ DestroyWindow(gfx_hwnd); return false; }
        if(win_down(VK_UP)||win_down('W')) last_key='U';
        if(win_down(VK_DOWN)||win_down('S')) last_key='D';
        if(win_down(VK_LEFT)||win_down('A')) last_key='L';
        if(win_down(VK_RIGHT)||win_down('D')) last_key='R';
        if(!present()) return false;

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
