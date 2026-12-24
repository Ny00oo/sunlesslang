#include "winhost.h"
#include "diagnostic.h"
#ifdef _WIN32
#include <errno.h>
#include <math.h>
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
#if !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY)
    win_audio_close();
#endif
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
#include "raster3d.h"
static Raster3D terrain;
static void *gfx_bits;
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
    return (key>=VK_LEFT&&key<=VK_DOWN)||(key>='A'&&key<='Z')||
           (key>='0'&&key<='9')||key==VK_TAB||key==VK_SHIFT||
           key==VK_CONTROL||key==VK_RETURN||key==VK_SPACE||key==VK_ESCAPE;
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

// Mouse look is opt-in. Sample once per Frame so physics substeps and
// repeated getters never consume motion twice or lose one axis.
static bool looking;
static POINT center, saved_cursor;
static int delta_x,delta_y;

int win_delta_x(void){return looking?delta_x:0;}
int win_delta_y(void){return looking?delta_y:0;}

static bool active_client(void){
    return gfx_hwnd&&GetFocus()==gfx_hwnd&&GetForegroundWindow()==gfx_hwnd&&!IsIconic(gfx_hwnd);
}

bool win_mouse_capture(bool enabled){
    if(!enabled||!active_client()){
        if(looking){
            looking=false;
            ClipCursor(NULL);
            SetCursor(LoadCursorW(NULL,(LPCWSTR)IDC_ARROW));
            if(active_client()) SetCursorPos(saved_cursor.x,saved_cursor.y);
            forget_mouse();
        }
        delta_x=delta_y=0;
        return !enabled;
    }
    if(looking) return true;
    RECT r;
    POINT origin={0,0};
    if(!GetClientRect(gfx_hwnd,&r)||r.right<2||r.bottom<2||
       !ClientToScreen(gfx_hwnd,&origin)||!GetCursorPos(&saved_cursor)) return false;
    OffsetRect(&r,origin.x,origin.y);
    center=(POINT){(r.left+r.right)/2,(r.top+r.bottom)/2};
    if(!ClipCursor(&r)) return false;
    if(!SetCursorPos(center.x,center.y)){
        ClipCursor(NULL);
        return false;
    }
    looking=true;
    SetCursor(NULL);
    return true;
}

static void sample_mouse(void){
    POINT pos;
    delta_x=delta_y=0;
    if(!looking) return;
    if(!active_client()||!GetCursorPos(&pos)||!SetCursorPos(center.x,center.y)){
        win_mouse_capture(false);
        return;
    }
    delta_x=pos.x-center.x;
    delta_y=pos.y-center.y;
}

static bool fullscreen;
static RECT restored;
static LONG framed;

// Both output and mouse picking use this exact integer viewport.
static RECT viewport(HWND hwnd){
    RECT area={0};
    GetClientRect(hwnd,&area);
    int w=area.right,h=area.bottom;
    int width=w<h*3/2?w:h*3/2,height=h<w*2/3?h:w*2/3;
    int x=(w-width)/2,y=(h-height)/2;
    return (RECT){x,y,x+width,y+height};
}

bool win_toggle_fullscreen(void){
    if(!gfx_hwnd||IsIconic(gfx_hwnd)) return false;
    MONITORINFO info={0};
    info.cbSize=sizeof info;
    if(!fullscreen){
        if(!GetMonitorInfoW(MonitorFromWindow(gfx_hwnd,MONITOR_DEFAULTTONEAREST),&info)||
           !GetWindowRect(gfx_hwnd,&restored)) return false;
        framed=GetWindowLongW(gfx_hwnd,GWL_STYLE);
    }
    RECT r=fullscreen?restored:info.rcMonitor;
    LONG style=fullscreen?framed:(LONG)(WS_VISIBLE|WS_POPUP);
    LONG old=SetWindowLongW(gfx_hwnd,GWL_STYLE,style);
    if(!old) return false;
    if(!SetWindowPos(gfx_hwnd,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,
                     SWP_FRAMECHANGED|SWP_NOOWNERZORDER)){
        SetWindowLongW(gfx_hwnd,GWL_STYLE,old);
        return false;
    }
    fullscreen=!fullscreen;
    forget_mouse();
    return true;
}

static bool paint_buffer(HWND hwnd,HDC dc){
    RECT v=viewport(hwnd),area;
    if(!GetClientRect(hwnd,&area)) return false;
    int w=v.right-v.left,h=v.bottom-v.top;
    if(!w||!h) return true;
    if(area.right==600&&area.bottom==400)
        return BitBlt(dc,0,0,600,400,gfx_mem,0,0,SRCCOPY)!=0;
    RECT bars[]={{0,0,area.right,v.top},{0,v.bottom,area.right,area.bottom},
                 {0,v.top,v.left,v.bottom},{v.right,v.top,area.right,v.bottom}};
    for(int i=0;i<4;i++) if(!IsRectEmpty(&bars[i]))
        FillRect(dc,&bars[i],(HBRUSH)GetStockObject(BLACK_BRUSH));
    SetStretchBltMode(dc,COLORONCOLOR);
    return StretchBlt(dc,v.left,v.top,w,h,gfx_mem,0,0,600,400,SRCCOPY)!=0;
}

static void mouse_event_at(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    int x=(short)LOWORD(lp),y=(short)HIWORD(lp);
    RECT v=viewport(hwnd);
    if(GetFocus()!=hwnd||x<v.left||y<v.top||x>=v.right||y>=v.bottom){
        forget_mouse();
        return;
    }
    if(mouse_x<0){
        TRACKMOUSEEVENT track={sizeof track,TME_LEAVE,hwnd,0};
        if(!TrackMouseEvent(&track)) return;
    }
    mouse_x=(x-v.left)*600/(v.right-v.left);
    mouse_y=(y-v.top)*400/(v.bottom-v.top);
    mouse_left=msg==WM_LBUTTONDOWN||(msg!=WM_LBUTTONUP&&(wp&MK_LBUTTON));
    mouse_right=msg==WM_RBUTTONDOWN||(msg!=WM_RBUTTONUP&&(wp&MK_RBUTTON));
}

static HDC stage_dc;
static HBITMAP stage_bmp;
static HGDIOBJ stage_old;
static uint32_t *stage_pixels;

static void gfx_cleanup(void) {
    win_mouse_capture(false);
    if(stage_dc){
        SelectObject(stage_dc,stage_old);
        DeleteObject(stage_bmp);
        DeleteDC(stage_dc);
    }
    if (frame_timer) CloseHandle(frame_timer);
    if (gfx_key != INVALID_HANDLE_VALUE) CloseHandle(gfx_key);
    if (gfx_old) SelectObject(gfx_mem, gfx_old);
    if (gfx_bmp) DeleteObject(gfx_bmp);
    if (gfx_mem) DeleteDC(gfx_mem);
    if (gfx_hwnd) DestroyWindow(gfx_hwnd);
}

static LRESULT CALLBACK gfx_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if(msg==WM_PRINTCLIENT&&gfx_old){
        paint_buffer(hwnd,(HDC)wp);
        return 0;
    }
    if((msg==WM_KEYDOWN&&wp==VK_F11)||
       (msg==WM_SYSKEYDOWN&&wp==VK_RETURN&&(lp&(1L<<29)))){
        if(!(lp&(1L<<30))&&GetFocus()==hwnd) win_toggle_fullscreen();
        return 0;
    }
    if (msg == WM_ERASEBKGND) return 1;
    switch(msg){
    case WM_SETCURSOR:
        if(looking&&LOWORD(lp)==HTCLIENT){SetCursor(NULL);return TRUE;}
        break;
    case WM_MOVE: case WM_SIZE: case WM_KILLFOCUS: case WM_DESTROY:
    case WM_CANCELMODE: case WM_CAPTURECHANGED:
        win_mouse_capture(false);
        break;
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP:
        mouse_event_at(hwnd,msg,wp,lp);
        return 0;
    case WM_MOUSELEAVE:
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
        BITMAPINFO dib={0};
        dib.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        dib.bmiHeader.biWidth=R3_WIDTH;
        dib.bmiHeader.biHeight=-R3_HEIGHT;
        dib.bmiHeader.biPlanes=1;
        dib.bmiHeader.biBitCount=32;
        dib.bmiHeader.biCompression=BI_RGB;
        gfx_bmp = CreateDIBSection(hdc,&dib,DIB_RGB_COLORS,&gfx_bits,NULL,0);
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
    bool shown=paint_buffer(gfx_hwnd,hdc);
    ReleaseDC(gfx_hwnd,hdc);
    return shown!=0;
}

static int cam_x,cam_y;
static bool world;

bool win_camera(int x,int y){
    if(!gfx_hwnd||!gfx_old) return false;
    cam_x=x;cam_y=y;world=true;
    return true;
}

bool win_hud_rect(int x,int y,int w,int h,int rgb){
    if(!gfx_hwnd||!gfx_old||x<0||y<0||x>=600||y>=400||w<1||h<1||
       w>600-x||h>400-y||rgb<0||rgb>0xffffff) return false;
    RECT rect={x,y,x+w,y+h};
    HBRUSH brush=(HBRUSH)GetStockObject(DC_BRUSH);
    if(!brush||SetDCBrushColor(gfx_mem,RGB(rgb>>16,rgb>>8,rgb))==CLR_INVALID) return false;
    return FillRect(gfx_mem,&rect,brush)!=0;
}

// Clip in 64 bits before narrowing (including opposite I32 camera extremes).
static int edge(int64_t v,int limit){return v<0?0:v>limit?limit:(int)v;}
bool win_rect(int x,int y,int w,int h,int rgb){
    if(!world) return win_hud_rect(x,y,w,h,rgb);
    if(!gfx_hwnd||!gfx_old||w<1||h<1||rgb<0||rgb>0xffffff) return false;
    int64_t dx=(int64_t)x-cam_x,dy=(int64_t)y-cam_y;
    int l=edge(dx,600),r=edge(dx+w,600),t=edge(dy,400),b=edge(dy+h,400);
    return l==r||t==b||win_hud_rect(l,t,r-l,b-t,rgb);
}

// Inclusive integer disk. Scan only visible rows, even at I32_MAX radius.
// Correct rounding near perfect squares before clipping each horizontal span.
bool win_circle(int cx,int cy,int radius,int rgb){
    if(!gfx_hwnd||!gfx_old||radius<0||rgb<0||rgb>0xffffff) return false;
    int64_t x=(int64_t)cx-cam_x,y=(int64_t)cy-cam_y;
    if(x+radius<0||x-radius>=600) return true;
    int first=edge(y-radius,400),end=edge(y+radius+1,400);
    for(int row=first;row<end;row++){
        int64_t dy=row-y;
        int64_t square=(int64_t)radius*radius-dy*dy;
        int64_t half=(int64_t)sqrt((double)square);
        if(half*half>square) half--;
        if((half+1)*(half+1)<=square) half++;
        int l=edge(x-half,600),r=edge(x+half+1,600);
        if(l<r&&!win_hud_rect(l,row,r-l,1,rgb)) return false;
    }
    return true;
}

// Interpolate on the dominant axis from the smaller coordinate. This gives
// identical pixels in reverse, without walking a potentially huge hidden prefix.
bool win_line(int x1,int y1,int x2,int y2,int rgb){
    if(!gfx_hwnd||!gfx_old||rgb<0||rgb>0xffffff) return false;
    int64_t ax=(int64_t)x1-cam_x,ay=(int64_t)y1-cam_y;
    int64_t bx=(int64_t)x2-cam_x,by=(int64_t)y2-cam_y;
    bool steep=llabs(by-ay)>llabs(bx-ax);
    int64_t a=steep?ay:ax,b=steep?by:bx,u=steep?ax:ay,v=steep?bx:by;
    if(a>b){
        int64_t tmp=a;a=b;b=tmp;
        tmp=u;u=v;v=tmp;
    }
    int first=edge(a,steep?400:600),end=edge(b+1,steep?400:600);
    int limit=steep?600:400;
    if(first==end||(u<0&&v<0)||(u>=limit&&v>=limit)) return true;
    if(u==v){
        return steep?win_hud_rect((int)u,first,1,end-first,rgb):
                     win_hud_rect(first,(int)u,end-first,1,rgb);
    }
    // Both differences are at most UINT32_MAX. Their product plus the
    // rounding bias fits uint64_t. A zero-length line took the span path.
    uint64_t length=(uint64_t)(b-a),rise=(uint64_t)llabs(v-u);
    COLORREF color=RGB(rgb>>16,rgb>>8,rgb);
    for(int i=first;i<end;i++){
        int64_t step=(int64_t)(((uint64_t)(i-a)*rise+length/2)/length);
        int64_t j=u+(v<u?-step:step);
        if(j>=0&&j<limit&&!SetPixelV(gfx_mem,steep?(int)j:i,steep?i:(int)j,color))
            return false;
    }
    return true;
}

static bool surface(void){
    if(stage_dc) return true;
    BITMAPINFO info={0};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=600;
    info.bmiHeader.biHeight=-400;
    info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;
    void *bits=NULL;
    HDC dc=CreateCompatibleDC(gfx_mem);
    if(!dc) return false;
    HBITMAP image=CreateDIBSection(gfx_mem,&info,DIB_RGB_COLORS,&bits,NULL,0);
    HGDIOBJ old=image&&bits?SelectObject(dc,image):NULL;
    if(!old){
        if(image) DeleteObject(image);
        DeleteDC(dc);
        return false;
    }
    stage_dc=dc;stage_bmp=image;stage_old=old;stage_pixels=bits;
    return true;
}

static bool valid_image(WinImage img){
    return img.data&&img.width&&img.height&&img.width<=(8388608u/4)/img.height&&
           img.length==img.width*img.height*4;
}

// Write only visible texels into a reusable top-down premultiplied BGRA DIB.
// Sampling relative to the original destination avoids rescaling clipped edges.
static void raster(WinImage img,int sx,int sy,int sw,int sh,int64_t x,int64_t y,int w,int h){
    int l=edge(x,600),r=edge(x+w,600),t=edge(y,400),b=edge(y+h,400);
    for(int j=t;j<b;j++){
        size_t row=(sy+(j-y)*sh/h)*img.width+sx;
        for(int i=l;i<r;i++){
            const unsigned char *p=img.data+4*(row+(i-x)*sw/w);
            unsigned a=p[3];
            stage_pixels[j*600+i]=(a<<24)|(((p[0]*a+127)/255)<<16)|
                                  (((p[1]*a+127)/255)<<8)|((p[2]*a+127)/255);
        }
    }
}

static bool composite(int l,int t,int r,int b){
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    return AlphaBlend(gfx_mem,l,t,r-l,b-t,stage_dc,l,t,r-l,b-t,blend)!=0;
}

bool win_region(int x,int y,int w,int h,int sx,int sy,int sw,int sh,WinImage img){
    if(!gfx_hwnd||!gfx_old||!valid_image(img)||w<1||h<1||sx<0||sy<0||sw<1||sh<1||
       (uint64_t)sx+sw>img.width||(uint64_t)sy+sh>img.height) return false;
    int64_t dx=(int64_t)x-cam_x,dy=(int64_t)y-cam_y;
    int l=edge(dx,600),r=edge(dx+w,600),t=edge(dy,400),b=edge(dy+h,400);
    if(l==r||t==b) return true;
    if(!surface()||!GdiFlush()) return false;
    raster(img,sx,sy,sw,sh,dx,dy,w,h);
    return composite(l,t,r,b);
}

bool win_sprite(int x,int y,int w,int h,uint64_t width,uint64_t height,
                const unsigned char *pixels,size_t length){
    if(!world&&(x<0||y<0||x>=600||y>=400||w>600-x||h>400-y)) return false;
    WinImage img={width,height,pixels,length};
    return valid_image(img)&&win_region(x,y,w,h,0,0,(int)width,(int)height,img);
}

bool win_tilemap(int x,int y,int cols,int rows,int tw,int th,int dw,int dh,
                 WinImage img,const unsigned char *ids,size_t size){
    if(!gfx_hwnd||!gfx_old||!valid_image(img)||!ids||cols<1||rows<1||
       size>8388608u||(uint64_t)cols*rows!=size||tw<1||th<1||dw<1||dh<1||
       img.width%tw||img.height%th) return false;
    int across=(int)img.width/tw,total=across*((int)img.height/th);
    int64_t dx=(int64_t)x-cam_x,dy=(int64_t)y-cam_y;
    int l=edge(dx,600),r=edge(dx+(int64_t)cols*dw,600);
    int t=edge(dy,400),b=edge(dy+(int64_t)rows*dh,400);
    if(l==r||t==b) return true;
    if(!surface()||!GdiFlush()) return false;
    int first=(int)((l-dx)/dw),last=(int)((r-1-dx)/dw);
    int top=(int)((t-dy)/dh),bottom=(int)((b-1-dy)/dh);
    for(int j=top;j<=bottom;j++){
        for(int i=first;i<=last;i++){
            int id=ids[j*cols+i];
            if(id>=total) return false;
            raster(img,id%across*tw,id/across*th,tw,th,
                   dx+(int64_t)i*dw,dy+(int64_t)j*dh,dw,dh);
        }
    }
    return composite(l,t,r,b);
}

#include "raycast.h"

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
bool win_draw3d(const int *args,int count){
    if(!gfx_hwnd||!gfx_old||!gfx_bits) return false;
    if(count==0) return raster_shadow_end(&terrain);
    if(count==5) return raster_shadow_begin(&terrain,args);
    if(count==6) return raster_light(&terrain,args);
    if(count==8) return GdiFlush()&&raster_begin(&terrain,gfx_bits,args);
    return raster_face(&terrain,args,count==10?3:count==13?4:0);
}

bool win_uv(const int *args,int vertices,WinImage img){
    if(!gfx_hwnd||!valid_image(img)) return false;
    RasterTexture tex={img.data,(int)img.width,(int)img.height};
    return raster_uv(&terrain,args,vertices,&tex);
}

int win_frame(void){
    terrain.pixels=NULL;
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
    sample_mouse();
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

#ifndef SUNLESS_WIN_CHECK
#include "../tools/cli/resource.h"
bool win_ai_guide(void){
    HRSRC resource=FindResourceW(NULL,MAKEINTRESOURCEW(SUNLESS_AI_GUIDE),MAKEINTRESOURCEW(10));
    if(!resource) return false;
    DWORD length=SizeofResource(NULL,resource);
    HGLOBAL data=LoadResource(NULL,resource);
    const void *bytes=data?LockResource(data):NULL;
    if(!bytes||!length||length>8388608) return false;
    // RCDATA has no terminator. win_console needs one for UTF-16 conversion.
    char *text=malloc((size_t)length+1);
    if(!text) return false;
    memcpy(text,bytes,length);
    text[length]=0;
    bool ok=win_console(text,length);
    free(text);
    return ok;
}
#endif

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

enum Action { HOST_DIR, HOST_INPUT, HOST_TEMP, HOST_SCORE, HOST_LOG };
static int child(HANDLE parent,wchar_t *leaf,enum Action action,HANDLE *out){
    if(!component(leaf)) return EACCES;
    USHORT bytes=(USHORT)(wcslen(leaf)*sizeof *leaf);
    UNICODE_STRING name={bytes,bytes,leaf};
    OBJECT_ATTRIBUTES attr={.Length=sizeof attr,.RootDirectory=parent,.ObjectName=&name,.Attributes=OBJ_CASE_INSENSITIVE};
    IO_STATUS_BLOCK io;
    bool dir=action==HOST_DIR,create=action==HOST_TEMP;
    ULONG access=FILE_READ_ATTRIBUTES|SYNCHRONIZE|
        (dir?FILE_TRAVERSE:create?(FILE_WRITE_DATA|DELETE):FILE_READ_DATA);
#ifndef SUNLESS_WIN_CHECK
    if(action==HOST_SCORE) access|=FILE_APPEND_DATA;
    if(action==HOST_LOG) access=FILE_READ_ATTRIBUTES|SYNCHRONIZE|FILE_APPEND_DATA;
#endif
    ULONG share=(create||action==HOST_SCORE)?0:(FILE_SHARE_READ|FILE_SHARE_WRITE);
    HANDLE h=NULL;
    ULONG disposition=create?FILE_CREATE:FILE_OPEN;
#ifndef SUNLESS_WIN_CHECK
    if(action==HOST_LOG) disposition=FILE_OPEN_IF;
#endif
    ULONG flags=FILE_OPEN_REPARSE_POINT|FILE_SYNCHRONOUS_IO_NONALERT|
        (dir?FILE_DIRECTORY_FILE:FILE_NON_DIRECTORY_FILE);
    // Acquire list access when permitted, preserving traverse-only grants.
    NTSTATUS status=-1;
#ifndef SUNLESS_WIN_CHECK
    if(dir) status=NtCreateFile(&h,access|FILE_LIST_DIRECTORY,&attr,&io,NULL,
                                FILE_ATTRIBUTE_NORMAL,share,disposition,flags,NULL,0);
#endif
    if(status<0) status=NtCreateFile(&h,access,&attr,&io,NULL,FILE_ATTRIBUTE_NORMAL,share,
                                     disposition,flags,NULL,0);
    if(status<0) return file_error(RtlNtStatusToDosError(status));
    if(!disk_object(h,dir)){
        CloseHandle(h);
        return EACCES;
    }
    *out=h;
    return 0;
}

#ifndef SUNLESS_WIN_CHECK
// Fixed host path, independent of both guest grants. Pin the directory and
// open the leaf relative to it, rejecting reparse points and hard links.
void win_append_log(const char *leaf,const char *record,size_t bytes){
    if(!CreateDirectoryW(L"error",NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS) return;
    HANDLE dir=CreateFileW(L"error",FILE_TRAVERSE|FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(dir==INVALID_HANDLE_VALUE) return;
    wchar_t *name=wide(leaf);
    HANDLE file=NULL;
    if(name&&disk_object(dir,true)&&!child(dir,name,HOST_LOG,&file)){
        BY_HANDLE_FILE_INFORMATION info;
        DWORD written=0;
        if(GetFileInformationByHandle(file,&info)&&info.nNumberOfLinks==1)
            WriteFile(file,record,(DWORD)bytes,&written,NULL);
        CloseHandle(file);
    }
    free(name);
    CloseHandle(dir);
}
#endif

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
            ULONG access=FILE_TRAVERSE|FILE_READ_ATTRIBUTES|SYNCHRONIZE;
            h=CreateFileW(drive,access|FILE_READ_DATA,
                FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
            if(h==INVALID_HANDLE_VALUE) h=CreateFileW(drive,access,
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

int win_list(const char *path,int (*accept)(void *,const char *),void *context){
#ifdef SUNLESS_WIN_CHECK
    (void)path;(void)accept;(void)context;
    return EIO;
#else
    // Enumerate the pinned directory itself. A duplicate shares its search cursor.
    HANDLE proc=GetCurrentProcess(),dir=NULL;
    if(!input_root||!DuplicateHandle(proc,input_root,proc,&dir,0,FALSE,DUPLICATE_SAME_ACCESS)) return EACCES;
    if(strcmp(path,".")){
        wchar_t *part=wide(path);
        if(!part){CloseHandle(dir);return EINVAL;}
        dir=descend(dir,part,L'/');
        free(part);
        if(!dir) return EACCES;
    }
    FILE_INFO_BY_HANDLE_CLASS info=FileIdBothDirectoryRestartInfo;
    unsigned char *block=malloc(65536);
    int err=block?0:ENOMEM;
    while(!err){
        if(!GetFileInformationByHandleEx(dir,info,block,65536)){
            DWORD code=GetLastError();
            if(code!=ERROR_NO_MORE_FILES&&code!=ERROR_FILE_NOT_FOUND) err=file_error(code);
            break;
        }
        info=FileIdBothDirectoryInfo;
        FILE_ID_BOTH_DIR_INFO *item=(void *)block;
        for(;;){
            size_t n=item->FileNameLength/sizeof(wchar_t);
            if(n<=255&&!(item->FileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE))){
                wchar_t name[256];
                memcpy(name,item->FileName,item->FileNameLength);
                name[n]=0;
                if(component(name)){
                    char *value=utf8(name);
                    if(!value) err=EINVAL;
                    else{err=accept(context,value);free(value);}
                }
            }
            if(err||!item->NextEntryOffset) break;
            item=(void *)((unsigned char *)item+item->NextEntryOffset);
        }
    }
    free(block);
    CloseHandle(dir);
    return err;
#endif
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

#ifndef SUNLESS_WIN_CHECK
// Only append a valid insertion to the existing, exclusively opened journal.
// The regular WriteAll path remains create-only, including highscore.dat.
static bool score_row(const unsigned char *row,uint32_t ranks[5]){
    if(memcmp(row,"SLS1",4)) return false;
    for(int i=0;i<5;i++){
        const unsigned char *p=row+4+4*i;
        uint32_t v=p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
        if(v>999999999||(v&&v%1000==0)||(i&&v>ranks[i-1])) return false;
        ranks[i]=v;
    }
    return true;
}

int win_score(const unsigned char *data,size_t size){
    uint32_t before[5],after[5];
    if(size!=24||!score_row(data,after)||!input_root||!output_root) return EINVAL;
    HANDLE dir=NULL,h=NULL;
    int err=child(input_root,L"save",HOST_DIR,&dir);
    if(err) return err;
    BY_HANDLE_FILE_INFORMATION a,b;
    bool same=GetFileInformationByHandle(dir,&a)&&GetFileInformationByHandle(output_root,&b)&&
        a.dwVolumeSerialNumber==b.dwVolumeSerialNumber&&a.nFileIndexLow==b.nFileIndexLow&&
        a.nFileIndexHigh==b.nFileIndexHigh;
    CloseHandle(dir);
    if(!same) return EACCES;
    err=child(output_root,L"highscore.dat",HOST_SCORE,&h);
    if(err) return err;
    unsigned char last[24];
    LARGE_INTEGER n;
    if(!GetFileInformationByHandle(h,&a)||a.nNumberOfLinks!=1||!GetFileSizeEx(h,&n)||
       n.QuadPart<24||n.QuadPart%24||n.QuadPart>8388608-24||
       win_read(h,last,24,true,n.QuadPart-24)!=24||!score_row(last,before)) err=EACCES;
    if(!err){
        int i=0;
        while(i<5&&after[i]==before[i]) i++;
        if(i==5||after[i]<=before[i]) err=EINVAL;
        for(int j=i+1;j<5;j++) if(after[j]!=before[j-1]) err=EINVAL;
    }
    DWORD wrote=0;
    if(!err&&(!WriteFile(h,data,24,&wrote,NULL)||wrote!=24||!FlushFileBuffers(h))) err=EIO;
    CloseHandle(h);
    return err;
}
#endif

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
