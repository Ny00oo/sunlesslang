#include "winhost.h"
#include "diagnostic.h"
#include "watchdog.h"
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
#include <xinput.h>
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

#ifndef SUNLESS_WIN_CHECK
#include "isolate.h"
#endif

int wmain(int argc,wchar_t **args){
#ifndef SUNLESS_WIN_CHECK
    if(argc>1&&!wcscmp(args[1],L"--isolate-ms")) return isolated_run(argc,args);
#endif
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
#include "wintext.h"
#include "window.h"
static Raster3D terrain;
static RenderProfile render;
static void *gfx_bits;
static HWND gfx_hwnd = NULL;
static HDC gfx_mem = NULL;
static HBITMAP gfx_bmp = NULL;
static HGDIOBJ gfx_old = NULL;
static int gfx_color = 0x46e682;
static HANDLE gfx_key = INVALID_HANDLE_VALUE;
static char last_key = 'R';
#include "win_gl.h"
static bool request_gl,auto_gl,renderer_failed;
void win_renderer(bool automatic){request_gl=true;auto_gl=automatic;}
bool win_renderer_failed(void){return renderer_failed;}
static HANDLE frame_timer;
static FrameClock frame_clock;
static POINT center,saved_cursor;

static bool native_open(void *ctx);
static bool native_poll(void *ctx);
static bool native_fullscreen(void *ctx,bool enable);
static bool native_capture(void *ctx,bool enable);
static void native_destroy(void *ctx);
static WindowState session={
    .host={NULL,native_open,native_poll,native_fullscreen,native_capture,native_destroy},
    .width=R3_WIDTH,.height=R3_HEIGHT,.x=-1,.y=-1
};

WindowState *win_input_window(void){return &session;}
bool win_down(int key){return window_down(&session,key);}
int win_mouse_x(void){return session.x;}
int win_mouse_y(void){return session.y;}
bool win_button(int button){
    return (button==1&&session.left)||(button==2&&session.right);
}
int win_delta_x(void){return session.dx;}
int win_delta_y(void){return session.dy;}

static bool active_client(void){
    return gfx_hwnd&&GetFocus()==gfx_hwnd&&GetForegroundWindow()==gfx_hwnd&&!IsIconic(gfx_hwnd);
}

bool win_mouse_capture(bool enabled){
    if(enabled&&!active_client()){
        window_capture(&session,false);
        return false;
    }
    return window_capture(&session,enabled);
}

static bool native_capture(void *ctx,bool enable){
    (void)ctx;
    if(!enable){
        ClipCursor(NULL);
        SetCursor(LoadCursorW(NULL,(LPCWSTR)IDC_ARROW));
        if(active_client()) SetCursorPos(saved_cursor.x,saved_cursor.y);
        return true;
    }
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
    SetCursor(NULL);
    return true;
}

static void sample_mouse(void){
    POINT pos;
    if(!session.captured) return;
    if(!active_client()||!GetCursorPos(&pos)||!SetCursorPos(center.x,center.y)){
        win_mouse_capture(false);
        return;
    }
    window_motion(&session,pos.x-center.x,pos.y-center.y);
}

static RECT restored;
static LONG framed;

// Both output and mouse picking use this exact integer viewport.
static WindowView viewport(HWND hwnd){
    RECT area={0};
    GetClientRect(hwnd,&area);
    return window_view(&session,area.right,area.bottom);
}

bool win_toggle_fullscreen(void){return window_toggle(&session);}

static bool native_fullscreen(void *ctx,bool enable){
    (void)ctx;
    if(!gfx_hwnd||IsIconic(gfx_hwnd)) return false;
    MONITORINFO info={0};
    info.cbSize=sizeof info;
    if(enable){
        if(!GetMonitorInfoW(MonitorFromWindow(gfx_hwnd,MONITOR_DEFAULTTONEAREST),&info)||
           !GetWindowRect(gfx_hwnd,&restored)) return false;
        framed=GetWindowLongW(gfx_hwnd,GWL_STYLE);
    }
    RECT r=enable?info.rcMonitor:restored;
    LONG style=enable?(LONG)(WS_VISIBLE|WS_POPUP):framed;
    LONG old=SetWindowLongW(gfx_hwnd,GWL_STYLE,style);
    if(!old) return false;
    if(!SetWindowPos(gfx_hwnd,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,
                     SWP_FRAMECHANGED|SWP_NOOWNERZORDER)){
        SetWindowLongW(gfx_hwnd,GWL_STYLE,old);
        return false;
    }
    return true;
}

static bool paint_buffer(HWND hwnd,HDC dc){
    WindowView view=viewport(hwnd);
    RECT v={view.left,view.top,view.left+view.width,view.top+view.height},area;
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
    window_pointer(&session,viewport(hwnd),x,y,
        msg==WM_LBUTTONDOWN||(msg!=WM_LBUTTONUP&&(wp&MK_LBUTTON)),
        msg==WM_RBUTTONDOWN||(msg!=WM_RBUTTONUP&&(wp&MK_RBUTTON)));
    if(session.x>=0) input_button(&session.input,258,(wp&MK_MBUTTON)!=0);
    // Button messages may be delivered without a preceding move. Arming
    // TME_LEAVE on a click can synthesize an immediate leave before polling.
    if(msg==WM_MOUSEMOVE&&session.x>=0){
        TRACKMOUSEEVENT track={sizeof track,TME_LEAVE,hwnd,0};
        if(!TrackMouseEvent(&track)) window_leave(&session);
    }
}

static void gfx_cleanup(void){
    window_destroy(&session);
}

static void native_destroy(void *ctx){
    (void)ctx;
    gl_close();
    win_text_close();
    raster_end(&terrain);
    if (frame_timer) CloseHandle(frame_timer);
    if (gfx_key != INVALID_HANDLE_VALUE) CloseHandle(gfx_key);
    if (gfx_old) SelectObject(gfx_mem, gfx_old);
    if (gfx_bmp) DeleteObject(gfx_bmp);
    if (gfx_mem) DeleteDC(gfx_mem);
    if (gfx_hwnd) DestroyWindow(gfx_hwnd);
}

static LRESULT CALLBACK gfx_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if(msg==WM_PRINTCLIENT&&gfx_old){
        if(gl_cpu()) paint_buffer(hwnd,(HDC)wp);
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
        if(session.captured&&LOWORD(lp)==HTCLIENT){SetCursor(NULL);return TRUE;}
        break;
    case WM_SETFOCUS: case WM_KILLFOCUS:
        window_focus(&session,msg==WM_SETFOCUS);
        break;
    case WM_MOVE: case WM_SIZE:
        window_changed(&session);
        break;
    case WM_CANCELMODE: case WM_CAPTURECHANGED:
        win_mouse_capture(false);
        break;
    case WM_CHAR:
        if(session.focused) input_utf16(&session.input,(uint16_t)wp);
        return 0;
    case WM_UNICHAR:
        if(wp==UNICODE_NOCHAR) return TRUE;
        if(session.focused) input_scalar(&session.input,wp<=0x10ffff?(int)wp:0xfffd);
        return 0;
    case WM_MOUSEWHEEL:
        if(session.focused){
            int64_t total=(int64_t)session.input.wheel+GET_WHEEL_DELTA_WPARAM(wp);
            session.input.wheel=total>INT32_MAX?INT32_MAX:total<INT32_MIN?INT32_MIN:(int)total;
        }
        return 0;
    case WM_MBUTTONDOWN: case WM_MBUTTONUP:
    case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP:
    case WM_RBUTTONDOWN: case WM_RBUTTONUP:
        mouse_event_at(hwnd,msg,wp,lp);
        return 0;
    case WM_MOUSELEAVE:
        window_leave(&session);
        break;
    }
    if((msg==WM_SYSKEYDOWN||msg==WM_SYSKEYUP)&&wp<256&&session.focused)
        input_button(&session.input,(int)wp,msg==WM_SYSKEYDOWN);
    if((msg==WM_KEYDOWN||msg==WM_KEYUP)&&wp<256&&
       window_key(&session,(int)wp,msg==WM_KEYDOWN)) return 0;
    if(msg==WM_DESTROY){
        gl_close();
        raster_end(&terrain);
        window_closed(&session);
        gfx_hwnd=NULL;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static bool ensure_gfx(void){return window_open(&session);}

static bool native_open(void *ctx) {
    (void)ctx;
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
        render=render_environment();
        RECT wr = {0, 0, R3_WIDTH*render.ui_scale/100, R3_HEIGHT*render.ui_scale/100};
        AdjustWindowRect(&wr, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
        gfx_hwnd = CreateWindowExW(0, L"SunlessGfxClass", L"Sunless Engine 2D (Nyilak / WASD, ESC: kilepes)",
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
            CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top, NULL, NULL, wc.hInstance, NULL);
        if (!gfx_hwnd) return false;
        HDC hdc = GetDC(gfx_hwnd);
        if(!hdc){native_destroy(NULL);return false;}
        gfx_mem = CreateCompatibleDC(hdc);
        BITMAPINFO dib={0};
        dib.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        dib.bmiHeader.biWidth=R3_WIDTH;
        dib.bmiHeader.biHeight=-R3_HEIGHT;
        dib.bmiHeader.biPlanes=1;
        dib.bmiHeader.biBitCount=32;
        dib.bmiHeader.biCompression=BI_RGB;
        gfx_bmp = CreateDIBSection(hdc,&dib,DIB_RGB_COLORS,&gfx_bits,NULL,0);
        gfx_old = gfx_mem&&gfx_bmp&&gfx_bits?SelectObject(gfx_mem,gfx_bmp):NULL;
        ReleaseDC(gfx_hwnd, hdc);
    }
    if(!gfx_old||!gfx_bits){native_destroy(NULL);return false;}
    if(request_gl&&!gl_open(gfx_hwnd)){
        gl_close();
        if(!auto_gl){
            renderer_failed=true;
            fputs("Sunless: OpenGL 3.3 Core Profile initialization failed. Use --renderer software.\n",stderr);
            native_destroy(NULL);
            return false;
        }
        fputs("Sunless renderer: software (OpenGL 3.3 Core unavailable)\n",stderr);
    }
    window_focus(&session,GetFocus()==gfx_hwnd);
    return true;
}

static bool pump_window(void){return window_poll(&session);}

// Load only the system implementation. Missing XInput leaves all pads offline.
static void poll_pads(void){
    typedef DWORD (WINAPI *ReadPad)(DWORD,XINPUT_STATE *);
    static ReadPad read_pad;
    static bool tried;
    static ULONGLONG retry[4];
    if(!session.focused) return;
    if(!tried){
        tried=true;
        HMODULE dll=LoadLibraryExW(L"xinput1_4.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dll) dll=LoadLibraryExW(L"xinput9_1_0.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(dll){
            FARPROC address=GetProcAddress(dll,"XInputGetState");
            memcpy(&read_pad,&address,sizeof read_pad);
        }
    }
    if(!read_pad) return;
    for(int i=0;i<4;i++){
        ULONGLONG now=GetTickCount64();
        if(now<retry[i]) continue;
        XINPUT_STATE state={0};
        bool online=read_pad((DWORD)i,&state)==ERROR_SUCCESS;
        retry[i]=online?0:now+500;
        XINPUT_GAMEPAD g=state.Gamepad;
        int axes[]={g.sThumbLX,g.sThumbLY,g.sThumbRX,g.sThumbRY,g.bLeftTrigger,g.bRightTrigger};
        input_pad(&session.input,i,online,g.wButtons,axes);
    }
}

static bool native_poll(void *ctx){
    (void)ctx;
    MSG msg;
    while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){
        if(msg.message==WM_QUIT){ raster_end(&terrain); return false; }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    poll_pads();
    return gfx_hwnd!=NULL;
}

static bool present(void){
    if(gpu.context){
        if(gl_present(gfx_hwnd,viewport(gfx_hwnd))) return true;
        if(!auto_gl||!gl_cpu()){
            renderer_failed=true;
            fputs("Sunless: OpenGL presentation failed.\n",stderr);
            return false;
        }
        gl_close();
        fputs("Sunless renderer: software (OpenGL presentation failed)\n",stderr);
    }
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

static bool win_acquire_surface(void *ctx,FrameSurface *out){
    (void)ctx;
    if(session.closed||!gfx_hwnd||!gfx_old||!gfx_bits||!GdiFlush()||!gl_cpu()) return false;
    *out=(FrameSurface){gfx_bits,R3_WIDTH,R3_HEIGHT,R3_WIDTH};
    return true;
}

static Raster2D win_raster2d(void){
    return (Raster2D){R3_WIDTH,R3_HEIGHT,cam_x,cam_y,{NULL,win_acquire_surface}};
}

bool win_hud_rect(int x,int y,int w,int h,int rgb){
    if(gpu.context&&!terrain.pixels){
        if(x<0||y<0||w>R3_WIDTH-x||h>R3_HEIGHT-y) return false;
        return gl_shape(x,y,w,h,-1,rgb);
    }
    return gfx_hwnd&&gfx_old&&raster_hud_rect(win_raster2d(),x,y,w,h,rgb);
}

bool win_rect(int x,int y,int w,int h,int rgb){
    if(!world) return win_hud_rect(x,y,w,h,rgb);
    if(gpu.context&&!terrain.pixels)
        return gl_shape((int64_t)x-cam_x,(int64_t)y-cam_y,w,h,-1,rgb);
    return gfx_hwnd&&gfx_old&&raster_rect(win_raster2d(),x,y,w,h,rgb);
}

bool win_circle(int cx,int cy,int radius,int rgb){
    // Keep squared distances within a signed GLSL integer.
    if(gpu.context&&!terrain.pixels&&radius>=0&&radius<=32767)
        return gl_shape((int64_t)cx-cam_x-radius,(int64_t)cy-cam_y-radius,
                        2*radius+1,2*radius+1,radius,rgb);
    return gfx_hwnd&&gfx_old&&raster_circle(win_raster2d(),cx,cy,radius,rgb);
}

bool win_line(int x1,int y1,int x2,int y2,int rgb){
    return gfx_hwnd&&gfx_old&&raster_line(win_raster2d(),x1,y1,x2,y2,rgb);
}

bool win_region(int x,int y,int w,int h,int sx,int sy,int sw,int sh,WinImage img){
    return gfx_hwnd&&gfx_old&&raster_region(win_raster2d(),x,y,w,h,sx,sy,sw,sh,img);
}

bool win_sprite(int x,int y,int w,int h,uint64_t width,uint64_t height,
                const unsigned char *pixels,size_t length){
    if(!world&&(x<0||y<0||x>=600||y>=400||w>600-x||h>400-y)) return false;
    WinImage img={width,height,pixels,length};
    return raster_image_valid(img)&&win_region(x,y,w,h,0,0,(int)width,(int)height,img);
}

bool win_tilemap(int x,int y,int cols,int rows,int tw,int th,int dw,int dh,
                 WinImage img,const unsigned char *ids,size_t size){
    return gfx_hwnd&&gfx_old&&raster_tilemap(win_raster2d(),x,y,cols,rows,tw,th,dw,dh,img,ids,size);
}

static bool ray_target_ready(void){return gfx_hwnd&&gfx_old;}
#include "raycast.h"

bool win_glyph(int x,int y,int rgb,int cp){
    if(cp<32||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff)||(cp>=127&&cp<=159)) return false;
    WCHAR units[2]={(WCHAR)cp,0};
    int count=1;
    if(cp>0xffff){
        cp-=0x10000;
        units[0]=(WCHAR)(0xd800+(cp>>10));
        units[1]=(WCHAR)(0xdc00+(cp&1023));
        count=2;
    }
    char text[5]={0};
    return WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,units,count,text,4,NULL,NULL)>0
        &&win_label(x,y,rgb,text);
}

bool win_label(int x,int y,int rgb,const char *message){
    return gfx_hwnd&&gfx_old&&raster_label(win_raster2d(),x,y,rgb,message,win_text_mask);
}

#ifdef SUNLESS_ENGINE_TEST
uint32_t win_pixel(int x,int y){return gl_cpu()?GetPixel(gfx_mem,x,y):CLR_INVALID;}
#endif

Raster3D *win_mesh_target(void){return gfx_hwnd&&gfx_old?&terrain:NULL;}

bool win_draw3d(const int *args,int count){
    if(count==8){
        if(!raster_begin_profile(&terrain,(FrameSource){NULL,win_acquire_surface},args,render)) return false;
        if(gpu.context&&render.scale==100){
            gpu.BindFramebuffer(GL_FRAMEBUFFER,gpu.canvas);
            glClear(GL_DEPTH_BUFFER_BIT);
            terrain.solid=gl_solid;
        }
        return true;
    }
    if(!gfx_hwnd||!gfx_old) return false;
    if(count==0) return raster_shadow_end(&terrain);
    if(count==5) return raster_shadow_begin(&terrain,args);
    if(count==6) return raster_light(&terrain,args);
    return raster_face(&terrain,args,count==10?3:count==13?4:0);
}

bool win_uv(const int *args,int vertices,WinImage img){
    if(!gfx_hwnd||!raster_image_valid(img)) return false;
    RasterTexture tex={img.data,(int)img.width,(int)img.height};
    return raster_uv(&terrain,args,vertices,&tex);
}

static bool win_ticks(void *ctx,int64_t *ticks){
    (void)ctx;
    LARGE_INTEGER now;
    if(!QueryPerformanceCounter(&now)) return false;
    *ticks=now.QuadPart;
    return true;
}

static bool win_wait_ticks(void *ctx,int64_t ticks,int64_t hz){
    (void)ctx;
    LARGE_INTEGER due;
    if(ticks>INT64_MAX/10000000) return false;
    due.QuadPart=-(ticks*10000000/hz+1);
    if(!SetWaitableTimer(frame_timer,&due,0,NULL,NULL,FALSE)) return false;
    HANDLE waits[]={watch_timer(),frame_timer};
    if(waits[0]) return WaitForMultipleObjects(2,waits,FALSE,INFINITE)==WAIT_OBJECT_0+1;
    return WaitForSingleObject(frame_timer,INFINITE)==WAIT_OBJECT_0;
}

static bool win_pump_frame(void *ctx){
    (void)ctx;
    if(!pump_window()) return false;
    sample_mouse();
    return true;
}

static bool win_present_frame(void *ctx,FrameView view){
    (void)ctx;
    // The DIB already selected in gfx_mem is the submitted surface.
    return view.pixels==gfx_bits&&view.width==R3_WIDTH&&view.height==R3_HEIGHT&&
           view.stride==R3_WIDTH&&present();
}

int win_frame(void){
    static const FrameHost host={NULL,win_ticks,win_wait_ticks,win_pump_frame,win_present_frame};
    raster_end(&terrain);
    if(session.closed) return 0;
    if(!ensure_gfx()) return -1;
    if(!frame_timer){
        LARGE_INTEGER frequency;
        if(!QueryPerformanceFrequency(&frequency)||
           !frame_start(&frame_clock,&host,frequency.QuadPart)) return -1;
        // CREATE_WAITABLE_TIMER_HIGH_RESOLUTION (Windows 10 1803+).
        frame_timer=CreateWaitableTimerExW(NULL,NULL,2,TIMER_MODIFY_STATE|SYNCHRONIZE);
        if(!frame_timer) frame_timer=CreateWaitableTimerW(NULL,FALSE,NULL);
        if(!frame_timer||!win_rect(0,0,600,400,0x121622)) return -1;
    }
    return frame_next(&frame_clock,&host,(FrameView){gfx_bits,R3_WIDTH,R3_HEIGHT,R3_WIDTH});
}

static bool win_gfx_cmd(const char *s, size_t n, bool *handled) {
    *handled = true;
    if (n == 7 && strncmp(s, "GFX_CLS", 7) == 0) {
        if (!ensure_gfx()) return false;
        return win_hud_rect(0,0,R3_WIDTH,R3_HEIGHT,0x121622);
    }
    if (n == 9 && strncmp(s, "GFX_COL:", 8) == 0) {
        if (!ensure_gfx()) return false;
        if (s[8] == 'G') gfx_color = 0x46e682;
        else if (s[8] == 'R') gfx_color = 0xf04b55;
        else if (s[8] == 'Y') gfx_color = 0xffd23c;
        else gfx_color = 0x78b4ff;
        return true;
    }
    if (n >= 9 && strncmp(s, "GFX_BOX:", 8) == 0) {
        if (!ensure_gfx()) return false;
        int gx = 0, gy = 0;
        char extra;
        if (sscanf(s + 8, "%3d:%3d%c", &gx, &gy, &extra) != 2 ||
            gx < 0 || gx >= 30 || gy < 0 || gy >= 20) return false;
        return win_hud_rect(gx*20+1,gy*20+1,18,18,gfx_color);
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
        HANDLE deadline=watch_timer();
        if(deadline) return WaitForSingleObject(deadline,90)==WAIT_TIMEOUT;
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

enum Action { HOST_DIR, HOST_INPUT, HOST_TEMP, HOST_RENAME_TEMP, HOST_SCORE, HOST_LOG, HOST_APP, HOST_LOCK, HOST_STALE };
static int child(HANDLE parent,wchar_t *leaf,enum Action action,HANDLE *out){
    if(!component(leaf)) return EACCES;
    USHORT bytes=(USHORT)(wcslen(leaf)*sizeof *leaf);
    UNICODE_STRING name={bytes,bytes,leaf};
    OBJECT_ATTRIBUTES attr={.Length=sizeof attr,.RootDirectory=parent,.ObjectName=&name,.Attributes=OBJ_CASE_INSENSITIVE};
    IO_STATUS_BLOCK io;
    bool dir=action==HOST_DIR||action==HOST_APP,create=action==HOST_TEMP||action==HOST_RENAME_TEMP;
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
    if(action==HOST_LOG||action==HOST_APP||action==HOST_LOCK) disposition=FILE_OPEN_IF;
    if(action==HOST_LOCK) share=0;
    if(action==HOST_STALE){access|=DELETE;share=0;}
#endif
    ULONG flags=FILE_OPEN_REPARSE_POINT|FILE_SYNCHRONOUS_IO_NONALERT|
        (dir?FILE_DIRECTORY_FILE:FILE_NON_DIRECTORY_FILE);
    if(action==HOST_TEMP) flags|=FILE_DELETE_ON_CLOSE;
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
        if(watch_poll()){err=EINTR;break;}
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

#ifdef SUNLESS_STAGE_TEST
static void score_stop(const char *point){
    const char *selected=getenv("SUNLESS_TEST_SCORE");
    if(selected&&!strcmp(selected,point)){
        fprintf(stderr,"score %s\n",point);
        fflush(stderr);
        Sleep(INFINITE);
    }
}
#endif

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
    if(!err&&!watch_charge(24)) err=EINTR;
#ifdef SUNLESS_STAGE_TEST
    if(!err) score_stop("before");
#endif
    if(!err&&(!WriteFile(h,data,24,&wrote,NULL)||wrote!=24)) err=EIO;
#ifdef SUNLESS_STAGE_TEST
    if(!err) score_stop("written");
#endif
    if(!err&&!FlushFileBuffers(h)) err=EIO;
#ifdef SUNLESS_STAGE_TEST
    if(!err) score_stop("flushed");
#endif
    CloseHandle(h);
    return err;
}
#endif

// Query the pinned parent, not a path or a guessed filesystem name.
enum CommitMode { LINK_NEW, RENAME_ARMED, RENAME_NORMAL };
static enum CommitMode commit_mode(HANDLE parent){
#ifdef SUNLESS_WIN_CHECK
    (void)parent;
    return LINK_NEW;
#else
    DWORD flags=0;
    wchar_t fs[32]={0};
    if(!GetVolumeInformationByHandleW(parent,NULL,0,NULL,NULL,&flags,fs,32)) return RENAME_NORMAL;
    // The local FAT drivers allow renaming a delete-pending handle. NTFS does not.
    if(!_wcsicmp(fs,L"FAT32")||!_wcsicmp(fs,L"exFAT")) return RENAME_ARMED;
#ifdef SUNLESS_STAGE_TEST
    if(getenv("SUNLESS_TEST_RENAME")) return RENAME_NORMAL;
#endif
    return (flags&FILE_SUPPORTS_HARD_LINKS)?LINK_NEW:RENAME_NORMAL;
#endif
}

static bool deletion(HANDLE h,BOOL enabled){
    FILE_DISPOSITION_INFO info={enabled};
    return SetFileInformationByHandle(h,FileDispositionInfo,&info,sizeof info)!=0;
}

// Both commit operations use the pinned directory and ReplaceIfExists=false.
// FILE_LINK_INFORMATION and FILE_RENAME_INFORMATION have the same layout.
static int publish(HANDLE h,HANDLE parent,const wchar_t *leaf,enum CommitMode mode){
    size_t bytes=wcslen(leaf)*sizeof *leaf;
    ULONG len=(ULONG)(sizeof(FILE_RENAME_INFO)+bytes);
    FILE_RENAME_INFO *info=calloc(1,len);
    if(!info) return ENOMEM;
    info->RootDirectory=parent;
    info->FileNameLength=(DWORD)bytes;
    memcpy(info->FileName,leaf,bytes);
    IO_STATUS_BLOCK io;
    if(mode==RENAME_NORMAL&&!deletion(h,FALSE)){free(info);return EIO;}
    NTSTATUS status=NtSetInformationFile(h,&io,info,len,
        mode==LINK_NEW?FileLinkInformation:FileRenameInformation);
    // Keep cleanup armed across the rename. A kill here rolls back the new name.
    if(status>=0&&mode==RENAME_ARMED){
#ifdef SUNLESS_STAGE_TEST
        if(getenv("SUNLESS_TEST_PRECOMMIT")){
            fputs("rename pending\n",stderr);
            fflush(stderr);
            Sleep(INFINITE);
        }
#endif
        if(!deletion(h,FALSE)){free(info);return EIO;}
    }
    free(info);
    return status<0?file_error(RtlNtStatusToDosError(status)):0;
}

#if !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_ENGINE_TEST)
#include "storage/windows.inc"
#endif

int win_write(const char *path,const unsigned char *data,size_t size){
    wchar_t *name=wide(path),*leaf;
    if(!name) return EINVAL;
    HANDLE parent=NULL,h=NULL;
    int err=parent_of(output_root,name,&parent,&leaf);
    enum CommitMode mode=err?RENAME_NORMAL:commit_mode(parent);
    bool links=mode==LINK_NEW;
    unsigned char random[16];
    if(!err&&BCryptGenRandom(NULL,random,sizeof random,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)
        err=EIO;
    if(!err){
        wchar_t tmp[37]=L".sl-";
        for(size_t i=0;i<32;i++)
            tmp[4+i]=L"0123456789abcdef"[(random[i/2]>>(i%2*4))&15];
        err=child(parent,tmp,links?HOST_TEMP:HOST_RENAME_TEMP,&h);
        if(!err&&!links&&!deletion(h,TRUE)) err=EIO;
    }
    for(size_t n=0;!err&&n<size;){
        DWORD written=0;
        size_t chunk=watch_chunk(size-n);
        if(!watch_allow(chunk)){err=EINTR;break;}
        if(!WriteFile(h,data+n,(DWORD)chunk,&written,NULL)) err=file_error(GetLastError());
        else if(!written) err=EIO;
        else if(!watch_charge(written)) err=EINTR;
        else n+=written;
#ifdef SUNLESS_STAGE_TEST
        if(!err&&n<size&&!getenv("SUNLESS_TEST_CONTINUE")){
            fputs("staged chunk\n",stderr);
            fflush(stderr);
            Sleep(INFINITE);
        }
#endif
    }
    if(!err&&watch_poll()) err=EINTR;
    if(!err&&!FlushFileBuffers(h)) err=file_error(GetLastError());
    if(!err&&watch_poll()) err=EINTR;
    if(!err) err=publish(h,parent,leaf,mode);
    if(h&&err&&!links&&!deletion(h,TRUE)) err=EIO;
#ifdef SUNLESS_STAGE_TEST
    if(!err&&!getenv("SUNLESS_TEST_CONTINUE")){
        fputs(links?"published link\n":"published rename\n",stderr);
        fflush(stderr);
        Sleep(INFINITE);
    }
#endif
    if(h) CloseHandle(h);
    if(parent) CloseHandle(parent);
    free(name);
    return err;
}
#endif

#if defined(_WIN32) && defined(SUNLESS_CLI)
#include "../tools/cli/cli_host.inc"
#endif
