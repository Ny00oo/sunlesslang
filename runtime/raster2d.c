#include "watchdog.h"
#include "raster2d.h"
#include "utf8.h"
#include <math.h>
#include <stdlib.h>

static int edge(int64_t v,int limit){return v<0?0:v>limit?limit:(int)v;}

static bool acquire_buffer(FrameSource src,int width,int height,FrameSurface *out){
    return src.acquire&&src.acquire(src.context,out)&&out->pixels&&
           out->width>=width&&out->height>=height&&out->stride>=out->width&&
           (size_t)out->stride<=SIZE_MAX/sizeof(uint32_t)/(size_t)out->height;
}

static bool valid_shape(Raster2D dst,int rgb){
    return dst.width>0&&dst.height>0&&rgb>=0&&rgb<=0xffffff;
}

// All spans are clipped before narrowing to int. Never touch row padding.
static bool fill(Raster2D dst,FrameSurface *view,int x,int y,int w,int h,int rgb){
    if(!view->pixels&&!acquire_buffer(dst.output,dst.width,dst.height,view)) return false;
    for(int row=y;row<y+h;row++){
        uint32_t *line=view->pixels+(size_t)row*view->stride+x;
        for(int i=0;i<w;i++) line[i]=(uint32_t)rgb;
    }
    return true;
}

bool raster_hud_rect(Raster2D dst,int x,int y,int w,int h,int rgb){
    if(!valid_shape(dst,rgb)||x<0||y<0||w<1||h<1||w>dst.width-x||h>dst.height-y)
        return false;
    FrameSurface view={0};
    return fill(dst,&view,x,y,w,h,rgb);
}

bool raster_rect(Raster2D dst,int x,int y,int w,int h,int rgb){
    if(!valid_shape(dst,rgb)||w<1||h<1) return false;
    FrameSurface view={0};
    int64_t dx=(int64_t)x-dst.cam_x,dy=(int64_t)y-dst.cam_y;
    int l=edge(dx,dst.width),r=edge(dx+w,dst.width),t=edge(dy,dst.height),b=edge(dy+h,dst.height);
    return l==r||t==b||fill(dst,&view,l,t,r-l,b-t,rgb);
}

// Inclusive integer disk. Scan only visible rows, even at I32_MAX radius.
// Correct rounding near perfect squares before clipping each horizontal span.
bool raster_circle(Raster2D dst,int cx,int cy,int radius,int rgb){
    if(!valid_shape(dst,rgb)||radius<0) return false;
    FrameSurface view={0};
    int64_t x=(int64_t)cx-dst.cam_x,y=(int64_t)cy-dst.cam_y;
    if(x+radius<0||x-radius>=dst.width) return true;
    int first=edge(y-radius,dst.height),end=edge(y+radius+1,dst.height);
    for(int row=first;row<end;row++){
        int64_t dy=row-y;
        int64_t square=(int64_t)radius*radius-dy*dy;
        int64_t half=(int64_t)sqrt((double)square);
        if(half*half>square) half--;
        if((half+1)*(half+1)<=square) half++;
        int l=edge(x-half,dst.width),r=edge(x+half+1,dst.width);
        if(l<r&&!fill(dst,&view,l,row,r-l,1,rgb)) return false;
    }
    return true;
}

// Interpolate on the dominant axis from the smaller coordinate. This gives
// identical pixels in reverse, without walking a potentially huge hidden prefix.
bool raster_line(Raster2D dst,int x1,int y1,int x2,int y2,int rgb){
    if(!valid_shape(dst,rgb)) return false;
    FrameSurface view={0};
    int64_t ax=(int64_t)x1-dst.cam_x,ay=(int64_t)y1-dst.cam_y;
    int64_t bx=(int64_t)x2-dst.cam_x,by=(int64_t)y2-dst.cam_y;
    bool steep=llabs(by-ay)>llabs(bx-ax);
    int64_t a=steep?ay:ax,b=steep?by:bx,u=steep?ax:ay,v=steep?bx:by;
    if(a>b){
        int64_t tmp=a;a=b;b=tmp;
        tmp=u;u=v;v=tmp;
    }
    int first=edge(a,steep?dst.height:dst.width),end=edge(b+1,steep?dst.height:dst.width);
    int limit=steep?dst.width:dst.height;
    if(first==end||(u<0&&v<0)||(u>=limit&&v>=limit)) return true;
    if(u==v){
        return steep?fill(dst,&view,(int)u,first,1,end-first,rgb):
                     fill(dst,&view,first,(int)u,end-first,1,rgb);
    }
    // Both differences are at most UINT32_MAX. Their product plus the
    // rounding bias fits uint64_t. A zero-length line took the span path.
    uint64_t length=(uint64_t)(b-a),rise=(uint64_t)llabs(v-u);
    for(int i=first;i<end;i++){
        int64_t step=(int64_t)(((uint64_t)(i-a)*rise+length/2)/length);
        int64_t j=u+(v<u?-step:step);
        if(j>=0&&j<limit&&!fill(dst,&view,steep?(int)j:i,steep?i:(int)j,1,1,rgb))
            return false;
    }
    return true;
}

bool raster_image_valid(RasterImage img){
    return img.data&&img.width&&img.height&&img.width<=(8388608u/4)/img.height&&
           img.length==img.width*img.height*4;
}

// Match the old premultiplied sprite path: round each term independently.
static unsigned channel(unsigned fg,unsigned bg,unsigned a){
    return (fg*a+127)/255+(bg*(255-a)+127)/255;
}

static uint32_t over(const unsigned char *p,uint32_t bg){
    unsigned a=p[3];
    if(!a) return bg;
    if(a==255) return ((uint32_t)p[0]<<16)|((uint32_t)p[1]<<8)|p[2];
    return (channel(p[0],(bg>>16)&255,a)<<16)|
           (channel(p[1],(bg>>8)&255,a)<<8)|channel(p[2],bg&255,a);
}

// Sampling relative to the original destination avoids rescaling clipped edges.
static bool raster(Raster2D dst,FrameSurface target,RasterImage img,int sx,int sy,int sw,int sh,int64_t x,int64_t y,int w,int h){
    int l=edge(x,dst.width),r=edge(x+w,dst.width),t=edge(y,dst.height),b=edge(y+h,dst.height);
    for(int j=t;j<b;j++){
        if(h>=16&&(j&15)==0&&watch_poll()) return false;
        size_t row=(sy+(j-y)*sh/h)*img.width+sx;
        for(int i=l;i<r;i++){
            const unsigned char *p=img.data+4*(row+(i-x)*sw/w);
            uint32_t *pixel=target.pixels+(size_t)j*target.stride+i;
            *pixel=over(p,*pixel);
        }
    }
    return true;
}

bool raster_region(Raster2D dst,int x,int y,int w,int h,int sx,int sy,int sw,int sh,RasterImage img){
    if(dst.width<1||dst.height<1||!raster_image_valid(img)||w<1||h<1||sx<0||sy<0||sw<1||sh<1||
       (uint64_t)sx+sw>img.width||(uint64_t)sy+sh>img.height) return false;
    int64_t dx=(int64_t)x-dst.cam_x,dy=(int64_t)y-dst.cam_y;
    int l=edge(dx,dst.width),r=edge(dx+w,dst.width),t=edge(dy,dst.height),b=edge(dy+h,dst.height);
    if(l==r||t==b) return true;
    FrameSurface target={0};
    if(!acquire_buffer(dst.output,dst.width,dst.height,&target)) return false;
    return raster(dst,target,img,sx,sy,sw,sh,dx,dy,w,h);
}

bool raster_tilemap(Raster2D dst,int x,int y,int cols,int rows,int tw,int th,int dw,int dh,
                 RasterImage img,const unsigned char *ids,size_t size){
    if(dst.width<1||dst.height<1||!raster_image_valid(img)||!ids||cols<1||rows<1||
       size>8388608u||(uint64_t)cols*rows!=size||tw<1||th<1||dw<1||dh<1||
       img.width%tw||img.height%th) return false;
    int across=(int)img.width/tw,total=across*((int)img.height/th);
    int64_t dx=(int64_t)x-dst.cam_x,dy=(int64_t)y-dst.cam_y;
    int l=edge(dx,dst.width),r=edge(dx+(int64_t)cols*dw,dst.width);
    int t=edge(dy,dst.height),b=edge(dy+(int64_t)rows*dh,dst.height);
    if(l==r||t==b) return true;
    int first=(int)((l-dx)/dw),last=(int)((r-1-dx)/dw);
    int top=(int)((t-dy)/dh),bottom=(int)((b-1-dy)/dh);
    // Reject invalid visible IDs before touching any destination pixel.
    if(total<256){
        for(int j=top;j<=bottom;j++){
            if(watch_poll()) return false;
            for(int i=first;i<=last;i++)
                if(ids[j*cols+i]>=total) return false;
        }
    }
    FrameSurface target={0};
    if(!acquire_buffer(dst.output,dst.width,dst.height,&target)) return false;
    for(int j=top;j<=bottom;j++){
        if(watch_poll()) return false;
        for(int i=first;i<=last;i++){
            int id=ids[j*cols+i];
            if(!raster(dst,target,img,id%across*tw,id/across*th,tw,th,
                   dx+(int64_t)i*dw,dy+(int64_t)j*dh,dw,dh)) return false;
        }
    }
    return true;
}

bool raster_label(Raster2D dst,int x,int y,int rgb,const char *text,TextProvider render){
    if(!valid_shape(dst,rgb)||x<0||x>=dst.width||y<0||y>=dst.height||!text) return false;
    int n=0;
    while(n<=8192&&text[n]) n++;
    if(n>8192) return false;
    if(!n) return true;
    for(int i=0;i<n;){
        int step=width(text+i,n-i);
        if(!step) return false;
        i+=step;
    }
    TextMask mask={0};
    if(!render||!render(text,dst.width-x,dst.height-y,&mask)) return false;
    if(mask.width<0||mask.height<0||mask.width>dst.width-x||mask.height>dst.height-y)
        return false;
    if(!mask.width||!mask.height) return true;
    if(!mask.data||mask.stride<mask.width||(size_t)mask.stride>SIZE_MAX/(size_t)mask.height)
        return false;
    FrameSurface view={0};
    if(!acquire_buffer(dst.output,dst.width,dst.height,&view)) return false;
    for(int j=0;j<mask.height;j++){
        uint32_t *row=view.pixels+(size_t)(y+j)*view.stride+x;
        const unsigned char *alpha=mask.data+(size_t)j*mask.stride;
        for(int i=0;i<mask.width;i++){
            unsigned a=alpha[i];
            if(!a) continue;
            uint32_t result=0;
            for(int bit=0;bit<24;bit+=8){
                unsigned fg=(rgb>>bit)&255,bg=(row[i]>>bit)&255;
                result|=((fg*a+bg*(255-a)+127)/255)<<bit;
            }
            row[i]=result;
        }
    }
    return true;
}
