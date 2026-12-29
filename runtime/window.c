#include "window.h"
#include <stdint.h>
#include <string.h>

void window_leave(WindowState *s){
    s->x=s->y=-1;
    s->left=s->right=false;
    for(int k=256;k<=258;k++) input_button(&s->input,k,false);
}

bool window_open(WindowState *s){
    if(s->closed||s->width<=0||s->height<=0) return false;
    if(s->opened) return true;
    window_leave(s);
    if(!s->host.open||!s->host.poll||!s->host.destroy) return false;
    if(!s->host.open(s->host.context)){
        window_focus(s,false);
        return false;
    }
    s->opened=true;
    return !s->closed;
}

bool window_capture(WindowState *s,bool enabled){
    if(enabled&&(!s->opened||!s->focused||s->closed)) return false;
    if(enabled==s->captured) return true;
    if(!s->host.capture) return false;
    if(!enabled) s->captured=false; // release may synchronously generate events
    bool ok=s->host.capture(s->host.context,enabled);
    if(enabled&&ok&&(!s->focused||s->closed)){
        s->host.capture(s->host.context,false);
        return false;
    }
    s->captured=enabled&&ok;
    s->dx=s->dy=0;
    if(!enabled) window_leave(s);
    return ok;
}

void window_changed(WindowState *s){
    window_capture(s,false);
    window_leave(s);
}

void window_focus(WindowState *s,bool focused){
    s->focused=focused&&!s->closed;
    if(!s->focused){
        window_changed(s);
        input_blur(&s->input);
        memset(s->keys,0,sizeof s->keys);
        s->escape=s->restart=false;
    }
}

void window_closed(WindowState *s){
    s->closed=true;
    window_focus(s,false);
}

void window_destroy(WindowState *s){
    window_closed(s);
    if(s->opened){
        s->opened=false;
        s->host.destroy(s->host.context);
    }
}

bool window_poll(WindowState *s){
    if(!s->opened||s->closed) return false;
    s->escape=s->restart=false;
    s->dx=s->dy=0;
    input_begin(&s->input);
    if(!s->host.poll(s->host.context)) window_closed(s);
    return !s->closed;
}

bool window_toggle(WindowState *s){
    if(!s->opened||s->closed||!s->host.fullscreen||
       !s->host.fullscreen(s->host.context,!s->fullscreen)||
       s->closed) return false;
    s->fullscreen=!s->fullscreen;
    window_changed(s);
    return true;
}

bool window_key(WindowState *s,int key,bool pressed){
    if(s->focused&&key>0&&key<256) input_button(&s->input,key,pressed);
    if(!s->focused||!((key>=37&&key<=40)||(key>='A'&&key<='Z')||
       (key>='0'&&key<='9')||key==9||key==16||key==17||key==13||key==32||key==27))
        return false;
    s->keys[key]=pressed;
    if(key==27&&pressed) s->escape=true;
    if(key=='R'&&pressed) s->restart=true;
    return true;
}

bool window_down(const WindowState *s,int key){
    return s->focused&&key>=0&&key<256&&
        (s->keys[key]||(key==27&&s->escape)||(key=='R'&&s->restart));
}

WindowView window_view(const WindowState *s,int w,int h){
    if(w<=0||h<=0||s->width<=0||s->height<=0) return (WindowView){0};
    int64_t fit_w=(int64_t)h*s->width/s->height,fit_h=(int64_t)w*s->height/s->width;
    int width=fit_w<w?(int)fit_w:w,height=fit_h<h?(int)fit_h:h;
    return (WindowView){(w-width)/2,(h-height)/2,width,height};
}

void window_pointer(WindowState *s,WindowView v,int x,int y,bool left,bool right){
    int64_t u=(int64_t)x-v.left,t=(int64_t)y-v.top;
    if(!s->focused||u<0||t<0||u>=v.width||t>=v.height){
        window_leave(s);
        return;
    }
    s->x=(int)(u*s->width/v.width);
    s->y=(int)(t*s->height/v.height);
    input_button(&s->input,256,left);
    input_button(&s->input,257,right);
    s->left=left;
    s->right=right;
}

void window_motion(WindowState *s,int dx,int dy){
    if(s->captured&&s->focused){
        s->dx=dx;
        s->dy=dy;
    }
}
