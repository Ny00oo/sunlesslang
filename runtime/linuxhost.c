#ifdef SUNLESS_X11
#define _POSIX_C_SOURCE 200809L
#include "winhost.h"
#include "watchdog.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>

enum { W=600,H=400 };
static Display *display;
static Window window;
static GC gc;
static Atom close_message;
static XImage *image;
static uint32_t pixels[H][W];
static WindowState session;
static Raster3D terrain;
static FrameClock clock_state;
static int camera_x,camera_y;
static bool world;
static int width=W,height=H;

static bool surface(void *ctx,FrameSurface *out){
    (void)ctx;
    if(!display||session.closed) return false;
    *out=(FrameSurface){pixels[0],W,H,W};
    return true;
}
static Raster2D canvas(void){
    return (Raster2D){W,H,camera_x,camera_y,{NULL,surface}};
}
WindowState *win_input_window(void){return &session;}
Raster3D *win_mesh_target(void){return display?&terrain:NULL;}
bool win_draw3d(const int *args,int n){
    if(n==8) return raster_begin(&terrain,(FrameSource){NULL,surface},args);
    if(!n) return raster_shadow_end(&terrain);
    if(n==5) return raster_shadow_begin(&terrain,args);
    if(n==6) return raster_light(&terrain,args);
    return raster_face(&terrain,args,n==10?3:n==13?4:0);
}
bool win_uv(const int *args,int count,WinImage img){
    if(!raster_image_valid(img)) return false;
    RasterTexture tex={img.data,(int)img.width,(int)img.height};
    return raster_uv(&terrain,args,count,&tex);
}
bool win_camera(int x,int y){camera_x=x;camera_y=y;world=true;return display!=NULL;}
bool win_hud_rect(int x,int y,int w,int h,int c){return raster_hud_rect(canvas(),x,y,w,h,c);}
bool win_rect(int x,int y,int w,int h,int c){
    return world?raster_rect(canvas(),x,y,w,h,c):win_hud_rect(x,y,w,h,c);
}
bool win_circle(int x,int y,int r,int c){return raster_circle(canvas(),x,y,r,c);}
bool win_line(int x,int y,int u,int v,int c){return raster_line(canvas(),x,y,u,v,c);}
bool win_region(int x,int y,int w,int h,int u,int v,int a,int b,WinImage img){
    return raster_region(canvas(),x,y,w,h,u,v,a,b,img);
}
bool win_sprite(int x,int y,int w,int h,uint64_t a,uint64_t b,const unsigned char *p,size_t n){
    WinImage img={a,b,p,n};
    return raster_image_valid(img)&&win_region(x,y,w,h,0,0,(int)a,(int)b,img);
}
bool win_tilemap(int x,int y,int c,int r,int a,int b,int w,int h,WinImage img,const unsigned char *ids,size_t size){
    return raster_tilemap(canvas(),x,y,c,r,a,b,w,h,img,ids,size);
}

// The X server's fixed font is rendered into a mask, so later CPU draws
// correctly cover text. No external font file is needed by the guest.
static bool mask(const char *text,int w,int h,TextMask *out){
    static unsigned char coverage[H*W];
    if(!display||w<=0||h<=0||w>W||h>H) return false;
    if(h>18) h=18;
    int span=(int)strlen(text)*10;
    if(w>span) w=span;
    Pixmap map=XCreatePixmap(display,window,w,h,DefaultDepth(display,DefaultScreen(display)));
    XSetForeground(display,gc,0);
    XFillRectangle(display,map,gc,0,0,w,h);
    XSetForeground(display,gc,0xffffff);
    XDrawString(display,map,gc,0,11,text,(int)strlen(text));
    XImage *m=XGetImage(display,map,0,0,w,h,AllPlanes,ZPixmap);
    XFreePixmap(display,map);
    if(!m) return false;
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) coverage[y*w+x]=XGetPixel(m,x,y)?255:0;
    XDestroyImage(m);
    *out=(TextMask){coverage,w,h,w};
    return true;
}
bool win_label(int x,int y,int rgb,const char *s){return raster_label(canvas(),x,y,rgb,s,mask);}
bool win_glyph(int x,int y,int rgb,int cp){
    char s[2]={cp>=32&&cp<=126?(char)cp:'?',0};
    return win_label(x,y,rgb,s);
}
static bool ray_target_ready(void){return display&&!session.closed;}
#include "raycast.h"

static int keycode(KeySym k){
    if(k>=XK_a&&k<=XK_z) return (int)(k-XK_a)+'A';
    if(k>=XK_Left&&k<=XK_Down) return (int)(k-XK_Left)+37;
    switch(k){
    case XK_Escape:return 27;
    case XK_Return:case XK_KP_Enter:return 13;
    case XK_BackSpace:return 8;
    case XK_Tab:return 9;
    case XK_Shift_L:case XK_Shift_R:return 16;
    case XK_Control_L:case XK_Control_R:return 17;
    default:return k<128?(int)k:0;
    }
}
static bool toggle(void *ctx,bool enabled){
    (void)ctx;
    XEvent msg={0};
    msg.xclient.type=ClientMessage;
    msg.xclient.window=window;
    msg.xclient.message_type=XInternAtom(display,"_NET_WM_STATE",False);
    msg.xclient.format=32;
    msg.xclient.data.l[0]=enabled;
    msg.xclient.data.l[1]=(long)XInternAtom(display,"_NET_WM_STATE_FULLSCREEN",False);
    return XSendEvent(display,DefaultRootWindow(display),False,
                      SubstructureNotifyMask|SubstructureRedirectMask,&msg)!=0;
}
static bool poll_events(void *ctx){
    (void)ctx;
    for(int i=0;i<512&&XPending(display);i++){
        XEvent e;
        XNextEvent(display,&e);
        switch(e.type){
        case ClientMessage:if((Atom)e.xclient.data.l[0]==close_message) return false;break;
        case DestroyNotify:return false;
        case ConfigureNotify:width=e.xconfigure.width;height=e.xconfigure.height;break;
        case FocusIn:case FocusOut:window_focus(&session,e.type==FocusIn);break;
        case LeaveNotify:window_leave(&session);break;
        case KeyPress:case KeyRelease:{
            KeySym sym=XLookupKeysym(&e.xkey,0);
            bool pressed=e.type==KeyPress;
            if(pressed&&sym==XK_F11) window_toggle(&session);
            int k=keycode(sym);
            window_key(&session,k,pressed);
            if(pressed){
                char text[8];KeySym translated;
                int n=XLookupString(&e.xkey,text,sizeof text,&translated,NULL);
                if(n==1&&(unsigned char)text[0]>=32) input_scalar(&session.input,(unsigned char)text[0]);
            }
            break;
        }
        case MotionNotify:case ButtonPress:case ButtonRelease:{
            bool l=session.left,r=session.right;
            int x,y;
            if(e.type==MotionNotify){x=e.xmotion.x;y=e.xmotion.y;}
            else{
                x=e.xbutton.x;y=e.xbutton.y;
                bool down=e.type==ButtonPress;
                if(e.xbutton.button==1) l=down;
                if(e.xbutton.button==3) r=down;
                if(down&&e.xbutton.button==4) session.input.wheel+=120;
                if(down&&e.xbutton.button==5) session.input.wheel-=120;
            }
            window_pointer(&session,window_view(&session,width,height),x,y,l,r);
            break;
        }
        }
    }
    return true;
}

static void cleanup(void){
    if(image) XDestroyImage(image);
    if(display) XCloseDisplay(display);
}
static bool create_window(void *ctx){
    (void)ctx;
    display=XOpenDisplay(NULL);
    if(!display){fputs("Sunless requires an X11 or XWayland display.\n",stderr);return false;}
    if(atexit(cleanup)) return false;
    int screen=DefaultScreen(display);
    window=XCreateSimpleWindow(display,DefaultRootWindow(display),0,0,W,H,0,0,0);
    XStoreName(display,window,"Sunless Engine");
    gc=DefaultGC(display,screen);
    close_message=XInternAtom(display,"WM_DELETE_WINDOW",False);
    XSetWMProtocols(display,window,&close_message,1);
    XSelectInput(display,window,KeyPressMask|KeyReleaseMask|FocusChangeMask|StructureNotifyMask|
                 ButtonPressMask|ButtonReleaseMask|PointerMotionMask|LeaveWindowMask);
    XMapWindow(display,window);
    window_focus(&session,true);
    return true;
}
static void destroy_window(void *ctx){(void)ctx;window_closed(&session);}
static WindowState session={.width=W,.height=H,.host={NULL,create_window,poll_events,toggle,NULL,destroy_window}};
static bool ticks(void *ctx,int64_t *n){
    (void)ctx;
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)) return false;
    *n=(int64_t)t.tv_sec*1000000000+t.tv_nsec;
    return true;
}
static bool wait_for(void *ctx,int64_t n,int64_t hz){
    (void)ctx;(void)hz;
    struct timespec t={n/1000000000,n%1000000000};
    return !nanosleep(&t,NULL)||errno==EINTR;
}
static bool pump(void *ctx){(void)ctx;return window_poll(&session);}
static bool present(void *ctx,FrameView frame){
    (void)ctx;
    WindowView v=window_view(&session,width,height);
    if(v.width<=0||v.height<=0) return true;
    if(v.width>8192||v.height>8192) return false;
    if(!image||image->width!=v.width||image->height!=v.height){
        if(image) XDestroyImage(image);
        int screen=DefaultScreen(display);
        image=XCreateImage(display,DefaultVisual(display,screen),DefaultDepth(display,screen),
            ZPixmap,0,NULL,v.width,v.height,32,0);
        if(!image||image->bits_per_pixel!=32||image->red_mask!=0xff0000) return false;
        image->data=calloc(v.height,(size_t)image->bytes_per_line);
        if(!image->data) return false;
        XClearWindow(display,window);
    }
    for(int y=0;y<v.height;y++){
        uint32_t *dst=(uint32_t *)(image->data+y*image->bytes_per_line);
        const uint32_t *src=frame.pixels+(y*H/v.height)*frame.stride;
        if(v.width==W) memcpy(dst,src,W*sizeof *src);
        else for(int x=0;x<v.width;x++) dst[x]=src[x*W/v.width];
    }
    XPutImage(display,window,gc,image,0,0,v.left,v.top,v.width,v.height);
    XFlush(display);
    return true;
}
int win_frame(void){
    static const FrameHost host={NULL,ticks,wait_for,pump,present};
    raster_end(&terrain);
    if(session.closed) return 0;
    if(!session.opened&&(!window_open(&session)||!frame_start(&clock_state,&host,1000000000))) return -1;
    return frame_next(&clock_state,&host,(FrameView){pixels[0],W,H,W});
}
bool win_down(int key){return window_down(&session,key);}
bool win_toggle_fullscreen(void){return window_toggle(&session);}
bool win_mouse_capture(bool on){return !on;}
int win_delta_x(void){return session.dx;}
int win_delta_y(void){return session.dy;}
int win_mouse_x(void){return session.x;}
int win_mouse_y(void){return session.y;}
bool win_button(int n){return n==1?session.left:n==2&&session.right;}
bool win_tone(int hz,int ms){(void)hz;(void)ms;return false;}
bool win_load(int slot,const unsigned char *p,size_t size){(void)slot;(void)p;(void)size;return false;}
bool win_loop(int slot){(void)slot;return false;}
bool win_play(int slot,int volume){(void)slot;(void)volume;return false;}
bool win_stop(int slot,bool unload){(void)slot;(void)unload;return false;}
bool win_volume(bool bg,int percent){(void)bg;(void)percent;return false;}
bool win_stop_music(void){return false;}
void win_audio_suspend(bool paused){(void)paused;}

// The launcher never interprets filenames as shell commands. Each game gets
// a fresh compiler, VM, X connection and resource store in a child process.
static int games(const struct dirent *e){
    const char *name=e->d_name;
    size_t n=strlen(name);
    struct stat st;
    return n>4&&n<=128&&name[0]!='.'&&!strcmp(name+n-4,".sun")&&
        strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-.")==n&&
        !lstat(name,&st)&&S_ISREG(st.st_mode);
}
static void label(Display *d,Window w,GC g,int x,int y,int c,const char *s){
    XSetForeground(d,g,c);
    XDrawString(d,w,g,x,y,s,(int)strlen(s));
}
int linux_menu(int (*run)(int,char **)){
    if(chdir("sunapps")){perror("sunapps");return 2;}
    Display *d=XOpenDisplay(NULL);
    if(!d){fputs("Sunless requires X11 or XWayland.\n",stderr);return 2;}
    Window w=XCreateSimpleWindow(d,DefaultRootWindow(d),0,0,640,470,0,0,0x101827);
    GC g=DefaultGC(d,DefaultScreen(d));
    XStoreName(d,w,"Sunless Apps");
    XSelectInput(d,w,ExposureMask|KeyPressMask|ButtonPressMask);
    Atom wmclose=XInternAtom(d,"WM_DELETE_WINDOW",False);
    XSetWMProtocols(d,w,&wmclose,1);
    XMapWindow(d,w);
    int selected=0;
    bool quit=false;
    const char *status="Ready";
    while(!quit){
        struct dirent **list=NULL;
        int n=scandir(".",&list,games,alphasort);
        if(n<0){perror("scan");XCloseDisplay(d);return 2;}
        if(selected>=n) selected=0;
        for(;;){
            XClearWindow(d,w);
            label(d,w,g,28,34,0x6aede2,"SUNLESS   /   LINUX     +     M16.7");
            label(d,w,g,28,61,0xb4c4e0,"LOCAL GAMES    /    sunapps");
            int first=selected/9*9;
            if(!n) label(d,w,g,28,111,0xffffff,"Add .sun files to sunapps and press R");
            for(int i=first;i<n&&i<first+9;i++){
                int y=82+36*(i-first);
                XSetForeground(d,g,i==selected?0x29716e:0x1d2b42);
                XFillRectangle(d,w,g,24,y,592,32);
                label(d,w,g,40,y+21,0xffffff,list[i]->d_name);
            }
            label(d,w,g,28,426,0x89e2dc,"Up/Down   Enter or click: play   C: check   R: refresh   Esc: quit");
            label(d,w,g,28,450,0xf4c678,status);
            XEvent e;XNextEvent(d,&e);
            if(e.type==ClientMessage&&(Atom)e.xclient.data.l[0]==wmclose){quit=true;break;}
            KeySym k=0;
            if(e.type==KeyPress) k=XLookupKeysym(&e.xkey,0);
            if(e.type==ButtonPress&&e.xbutton.button==1&&e.xbutton.x>=24&&e.xbutton.x<616&&
               e.xbutton.y>=82&&e.xbutton.y<406){
                int hit=first+(e.xbutton.y-82)/36;
                if(hit<n){selected=hit;k=XK_Return;}
            }
            if(k==XK_Escape){quit=true;break;}
            if(k==XK_r) break;
            if(!n) continue;
            if(k==XK_Up) selected=(selected+n-1)%n;
            if(k==XK_Down) selected=(selected+1)%n;
            if(k!=XK_Return&&k!=XK_c) continue;
            if(!games(list[selected])){status="Refresh required";break;}
            XUnmapWindow(d,w);
            XSync(d,False);
            pid_t pid=fork();
            if(pid==0){
                close(ConnectionNumber(d));
                char *file=list[selected]->d_name;
                char *args[]={"Sunless","--steps","0","--allow","console.write","run",file,"Main",NULL};
                char *check[]={"Sunless","check4",file,NULL};
                exit(k==XK_c?run(3,check):run(8,args));
            }
            int result=0;
            pid_t done=-1;
            if(pid>0) do{done=waitpid(pid,&result,0);}while(done<0&&errno==EINTR);
            status=done>0&&WIFEXITED(result)&&!WEXITSTATUS(result)?
                (k==XK_c?"Check passed":"Ready"):"Error - see terminal";
            XMapRaised(d,w);
            break;
        }
        for(int i=0;i<n;i++) free(list[i]);
        free(list);
    }
    XCloseDisplay(d);
    return 0;
}
#else
typedef int SunlessNoX11;
#endif
