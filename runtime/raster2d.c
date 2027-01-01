#include "watchdog.h"
#include "raster2d.h"
#include "utf8.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// SSE2 is part of the x86-64 baseline. Never emit it for other targets.
#if defined(__x86_64__) && defined(__SSE2__) && !defined(SUNLESS_NO_SIMD)
#include <emmintrin.h>
#define RASTER_SSE2
#endif
static int vector_mode=-1;
bool raster_simd(bool enabled){
#ifdef RASTER_SSE2
    vector_mode=enabled;
#else
    (void)enabled;
    vector_mode=0;
#endif
    return vector_mode!=0;
}

#ifdef RASTER_SSE2
// For 0 <= n <= 65025, ((n+128)*257)>>16 equals (n+127)/255.
// Keep the two rounded terms separate, just like channel().
static inline __m128i weighted(__m128i x,__m128i a){
    __m128i n=_mm_mullo_epi16(x,a);
    return _mm_mulhi_epu16(_mm_add_epi16(n,_mm_set1_epi16(128)),_mm_set1_epi16(257));
}
static inline __m128i blend_pair(__m128i fg,__m128i bg){
    __m128i a=_mm_shufflelo_epi16(fg,255);
    a=_mm_shufflehi_epi16(a,255);
    return _mm_add_epi16(weighted(fg,a),weighted(bg,_mm_sub_epi16(_mm_set1_epi16(255),a)));
}
static inline void blend_four(uint32_t *dst,__m128i rgba){
    __m128i z=_mm_setzero_si128(),mask=_mm_set1_epi32(0xff00ff);
    __m128i rb=_mm_and_si128(rgba,mask);
    __m128i fg=_mm_or_si128(_mm_andnot_si128(mask,rgba),
                  _mm_or_si128(_mm_slli_epi32(rb,16),_mm_srli_epi32(rb,16)));
    __m128i bg=_mm_loadu_si128((const __m128i *)dst);
    __m128i lo=blend_pair(_mm_unpacklo_epi8(fg,z),_mm_unpacklo_epi8(bg,z));
    __m128i hi=blend_pair(_mm_unpackhi_epi8(fg,z),_mm_unpackhi_epi8(bg,z));
    __m128i rgb=_mm_and_si128(_mm_packus_epi16(lo,hi),_mm_set1_epi32(0xffffff));
    // Preserve all 32 destination bits for a transparent source.
    __m128i keep=_mm_cmpeq_epi32(_mm_srli_epi32(fg,24),z);
    _mm_storeu_si128((__m128i *)dst,_mm_or_si128(rgb,_mm_and_si128(keep,bg)));
}
#endif

static int edge(int64_t v,int limit){return v<0?0:v>limit?limit:(int)v;}

static bool acquire_buffer(FrameSource src,int width,int height,FrameSurface *out){
    return src.acquire&&src.acquire(src.context,out)&&out->pixels&&
           out->width>=width&&out->height>=height&&out->stride>=out->width&&
           (size_t)out->stride<=SIZE_MAX/sizeof(uint32_t)/(size_t)out->height;
}

static bool valid_shape(Raster2D dst,int rgb){
    return dst.width>0&&dst.height>0&&rgb>=0&&rgb<=0xffffff;
}

typedef struct {int l,t,r,b;} Clip;
typedef void (*Paint)(const void *data,Clip clip);
typedef struct {
    Clip bounds;
    Paint paint;
    const void *data;
    uint64_t base,columns;
} Grid;
enum { SIDE=64, WAVE=128 };
static RasterRound execute;
void raster_executor(RasterRound round){execute=round;}

static bool large(Clip c){
    return execute&&(int64_t)(c.r-c.l)*(c.b-c.t)>=32768;
}

static void paint_tile(void *context,unsigned index){
    const Grid *g=context;
    uint64_t i=g->base+index;
    Clip c=g->bounds;
    c.l+=(int)(i%g->columns*SIDE);
    c.t+=(int)(i/g->columns*SIDE);
    if(c.r-c.l>SIDE) c.r=c.l+SIDE;
    if(c.b-c.t>SIDE) c.b=c.t+SIDE;
    g->paint(g->data,c);
}

// Calls are barriers, so no later layer can overtake a translucent sprite.
// Poll only on the owner and bound work between polls, including tiny map cells.
static bool tiled(Clip c,Paint paint,const void *data){
    uint64_t cols=((uint64_t)(c.r-c.l)+SIDE-1)/SIDE;
    uint64_t count=cols*(((uint64_t)(c.b-c.t)+SIDE-1)/SIDE);
    Grid g={c,paint,data,0,cols};
    for(;g.base<count;g.base+=WAVE){
        if(watch_poll()) return false;
        uint64_t left=count-g.base;
        execute(paint_tile,&g,left<WAVE?(unsigned)left:WAVE);
    }
    return !watch_poll();
}

typedef struct { FrameSurface view; int rgb; } Solid;
static void solid(const void *data,Clip c){
    const Solid *s=data;
    for(int row=c.t;row<c.b;row++){
        uint32_t *line=s->view.pixels+(size_t)row*s->view.stride;
        for(int i=c.l;i<c.r;i++) line[i]=(uint32_t)s->rgb;
    }
}

// All spans are clipped before narrowing to int. Never touch row padding.
static bool fill(Raster2D dst,FrameSurface *view,int x,int y,int w,int h,int rgb){
    if(!view->pixels&&!acquire_buffer(dst.output,dst.width,dst.height,view)) return false;
    Clip c={x,y,x+w,y+h};
    Solid s={*view,rgb};
    if(h>1&&large(c)) return tiled(c,solid,&s);
    solid(&s,c);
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

typedef struct { Solid color; int64_t x,y,radius; } Disk;
static void disk(const void *data,Clip c){
    const Disk *d=data;
    for(int row=c.t;row<c.b;row++){
        int64_t dy=row-d->y;
        int64_t square=d->radius*d->radius-dy*dy;
        int64_t half=(int64_t)sqrt((double)square);
        if(half*half>square) half--;
        if((half+1)*(half+1)<=square) half++;
        int l=edge(d->x-half,c.r),r=edge(d->x+half+1,c.r);
        if(l<c.l) l=c.l;
        if(l<r) solid(&d->color,(Clip){l,row,r,row+1});
    }
}

// Inclusive disk. Check the nearest row before borrowing the surface so
// a disk just outside a corner still succeeds without a provider call.
bool raster_circle(Raster2D dst,int cx,int cy,int radius,int rgb){
    if(!valid_shape(dst,rgb)||radius<0) return false;
    int64_t x=(int64_t)cx-dst.cam_x,y=(int64_t)cy-dst.cam_y;
    Clip c={edge(x-radius,dst.width),edge(y-radius,dst.height),
            edge(x+radius+1,dst.width),edge(y+radius+1,dst.height)};
    if(c.l==c.r||c.t==c.b) return true;
    int64_t dx=x-edge(x,dst.width-1),dy=y-edge(y,dst.height-1);
    if(dx*dx+dy*dy>(int64_t)radius*radius) return true;
    Disk d={{{0},rgb},x,y,radius};
    if(!acquire_buffer(dst.output,dst.width,dst.height,&d.color.view)) return false;
    if(large(c)) return tiled(c,disk,&d);
    disk(&d,c);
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

static void init_simd(void){
    if(vector_mode<0){
        const char *mode=getenv("SUNLESS_SIMD");
        raster_simd(!mode||strcmp(mode,"off")!=0);
    }
}

typedef struct {
    FrameSurface target;
    RasterImage img;
    int64_t x,y;
    int w,h,sx,sy,sw,sh;
} Sprite;

// Sample relative to the original destination even for partial edge tiles.
static bool raster(const Sprite *s,Clip c,bool poll){
    FrameSurface target=s->target;
    RasterImage img=s->img;
    int64_t x=s->x,y=s->y;
    int w=s->w,h=s->h,sw=s->sw,sh=s->sh,sx=s->sx,sy=s->sy;
    int l=c.l,r=c.r,t=c.t,b=c.b;
    for(int j=t;j<b;j++){
        if(poll&&h>=16&&(j&15)==0&&watch_poll()) return false;
        size_t row=(sy+(j-y)*sh/h)*img.width+sx;
        uint32_t *line=target.pixels+(size_t)j*target.stride;
        const unsigned char *src=img.data+4*row;
        int i=l;
        if(w==sw||w==2*sw){
            int shift=w!=sw;
#ifdef RASTER_SSE2
            if(vector_mode){
                if(shift&&i<r&&((i-x)&1)){
                    line[i]=over(src+4*((i-x)>>1),line[i]);
                    i++;
                }
                for(;r-i>=4;i+=4){
                    const unsigned char *p=src+4*((i-x)>>shift);
                    if(shift){
                        __m128i pair=_mm_loadl_epi64((const __m128i *)p);
                        blend_four(line+i,_mm_unpacklo_epi32(pair,pair));
                    }else blend_four(line+i,_mm_loadu_si128((const __m128i *)p));
                }
            }
#endif
            for(;i<r;i++) line[i]=over(src+4*((i-x)>>shift),line[i]);
        }else{
            for(;i<r;i++) line[i]=over(src+4*((i-x)*sw/w),line[i]);
        }
    }
    return true;
}

static void sprite(const void *data,Clip c){
    (void)raster(data,c,false);
}

bool raster_region(Raster2D dst,int x,int y,int w,int h,int sx,int sy,int sw,int sh,RasterImage img){
    if(dst.width<1||dst.height<1||!raster_image_valid(img)||w<1||h<1||sx<0||sy<0||sw<1||sh<1||
       (uint64_t)sx+sw>img.width||(uint64_t)sy+sh>img.height) return false;
    int64_t dx=(int64_t)x-dst.cam_x,dy=(int64_t)y-dst.cam_y;
    int l=edge(dx,dst.width),r=edge(dx+w,dst.width),t=edge(dy,dst.height),b=edge(dy+h,dst.height);
    if(l==r||t==b) return true;
    FrameSurface target={0};
    if(!acquire_buffer(dst.output,dst.width,dst.height,&target)) return false;
    init_simd();
    Sprite s={target,img,dx,dy,w,h,sx,sy,sw,sh};
    Clip c={l,t,r,b};
    return large(c)?tiled(c,sprite,&s):raster(&s,c,true);
}

typedef struct {
    Sprite cell;
    const unsigned char *ids;
    int cols,across;
} Map;

static bool draw_map(const Map *m,Clip c,bool poll){
    Sprite s=m->cell;
    int64_t x=s.x,y=s.y;
    int first=(int)((c.l-x)/s.w),last=(int)((c.r-1-x)/s.w);
    int top=(int)((c.t-y)/s.h),bottom=(int)((c.b-1-y)/s.h);
    for(int j=top;j<=bottom;j++){
        if(poll&&watch_poll()) return false;
        s.y=y+(int64_t)j*s.h;
        for(int i=first;i<=last;i++){
            int id=m->ids[j*m->cols+i];
            s.sx=id%m->across*s.sw;
            s.sy=id/m->across*s.sh;
            s.x=x+(int64_t)i*s.w;
            Clip part={s.x<c.l?c.l:(int)s.x,s.y<c.t?c.t:(int)s.y,
                       edge(s.x+s.w,c.r),edge(s.y+s.h,c.b)};
            if(!raster(&s,part,poll)) return false;
        }
    }
    return true;
}

static void map_tile(const void *data,Clip c){
    (void)draw_map(data,c,false);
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
    init_simd();
    Map map={{target,img,dx,dy,dw,dh,0,0,tw,th},ids,cols,across};
    Clip c={l,t,r,b};
    return large(c)?tiled(c,map_tile,&map):draw_map(&map,c,true);
}

typedef struct { FrameSurface view; TextMask mask; int x,y,rgb; } Label;
static void label_tile(const void *data,Clip c){
    const Label *label=data;
    FrameSurface view=label->view;
    TextMask mask=label->mask;
    int x=label->x,y=label->y,rgb=label->rgb;
    for(int j=c.t-y;j<c.b-y;j++){
        uint32_t *row=view.pixels+(size_t)(y+j)*view.stride+x;
        const unsigned char *alpha=mask.data+(size_t)j*mask.stride;
        for(int i=c.l-x;i<c.r-x;i++){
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
    Label label={view,mask,x,y,rgb};
    Clip c={x,y,x+mask.width,y+mask.height};
    if(large(c)) return tiled(c,label_tile,&label);
    label_tile(&label,c);
    return true;
}
