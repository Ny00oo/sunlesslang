#pragma once
#include "display.h"

/* Opaque XRGB backdrop and output. Layer pixels are straight ARGB8888.
   The supervisor owns all backing stores; no client addresses cross the ABI. */
enum { CX=400, CY=300, TILE=16, COLS=(CX+TILE-1)/TILE, ROWS=(CY+TILE-1)/TILE,
       MAX_LAYERS=5 };
_Static_assert(COLS<32,"tile row bitmap");
typedef struct {
    const U32 *pixels;
    unsigned capacity;
    int x,y,width,height,stride;
    unsigned opacity;
} Layer;
typedef struct { U32 row[ROWS]; } Damage;
typedef struct { unsigned tiles,changed,writes; } PaintStats;

static inline bool layer_valid(Layer l){
    return l.pixels && l.opacity<=255 && l.width>0 && l.width<=CX+TILE &&
           l.height>0 && l.height<=CY+TILE && l.stride>=l.width && l.stride<=CX+TILE &&
           l.x>=-l.width && l.x<=CX && l.y>=-l.height && l.y<=CY &&
           (unsigned)((l.height-1)*l.stride+l.width)<=l.capacity;
}
static inline void damage(Damage *d,int x,int y,int width,int height){
    if(width<=0 || height<=0 || x>=CX || y>=CY) return;
    int64_t end_x=(int64_t)x+width,end_y=(int64_t)y+height;
    if(end_x<=0 || end_y<=0) return;
    unsigned first=x<0?0:(unsigned)x/TILE;
    unsigned last=((end_x>CX?CX:(unsigned)end_x)+TILE-1)/TILE;
    U32 mask=(1u<<last)-(1u<<first);
    for(int j=y<0?0:y/TILE;j<ROWS && j*TILE<end_y;j++) d->row[j]|=mask;
}
static inline U32 over_pixel(U32 lower,U32 upper,unsigned a){
    if(!a) return lower;
    if(a==255) return upper&0xffffff;
    U32 result=0;
    for(unsigned shift=0;shift<24;shift+=8){
        unsigned x=(upper>>shift)&255,y=(lower>>shift)&255;
        result|=((x*a+y*(255-a)+127)/255)<<shift;
    }
    return result;
}
static inline U32 layer_pixel(const Layer *l,int x,int y){
    x-=l->x;y-=l->y;
    if((unsigned)x>=(unsigned)l->width || (unsigned)y>=(unsigned)l->height) return 0;
    return l->pixels[y*l->stride+x];
}
static inline U32 compose_pixel(const Layer *layers,unsigned count,int x,int y,U32 base){
    /* Stop at the first opaque sample. Blend the remaining stack back to front. */
    U32 rgb[MAX_LAYERS],alpha[MAX_LAYERS];
    unsigned n=0;
    while(count){
        const Layer *l=layers+--count;
        U32 p=layer_pixel(l,x,y);
        unsigned a=((p>>24)*l->opacity+127)/255;
        if(!a) continue;
        if(a==255){base=p&0xffffff;break;}
        rgb[n]=p;alpha[n++]=a;
    }
    while(n){
        n--;
        base=over_pixel(base,rgb[n],alpha[n]);
    }
    return base;
}

/* Half-open scaled edges match floor sampling in the full GOP presenter. */
static inline unsigned edge(unsigned n,unsigned size,unsigned logical){
    return (n*size+logical-1)/logical;
}
static inline bool compose(const U32 *base,U32 *back,const Layer *layers,unsigned count,
                           Damage dirty,bool first,Display d,volatile U32 *dst,PaintStats *stats){
    if(!base || !back || base==back || !dst || !stats || !display_valid(d) ||
       count>MAX_LAYERS || (count && !layers)) return false;
    for(unsigned i=0;i<count;i++) if(!layer_valid(layers[i])) return false;
    *stats=(PaintStats){0};
    if(first) damage(&dirty,0,0,CX,CY);
    for(unsigned ty=0;ty<ROWS;ty++){
        unsigned top=ty*TILE,bottom=top+TILE>CY?CY:top+TILE;
        if(!dirty.row[ty]) continue;
        for(unsigned tx=0;tx<COLS;tx++){
            if(!(dirty.row[ty]&(1u<<tx))) continue;
            unsigned left=tx*TILE,right=left+TILE>CX?CX:left+TILE;
            stats->tiles++;
            bool changed=first;
            for(unsigned y=top;y<bottom;y++) for(unsigned x=left;x<right;x++){
                unsigned k=y*CX+x;
                U32 value=compose_pixel(layers,count,x,y,base[k]&0xffffff);
                if(!changed && back[k]!=value) changed=true;
                back[k]=value;
            }
            if(!changed) continue;
            stats->changed++;
            unsigned x0=edge(left,d.width,CX),x1=edge(right,d.width,CX);
            unsigned y0=edge(top,d.height,CY),y1=edge(bottom,d.height,CY);
            stats->writes+=(x1-x0)*(y1-y0);
            for(unsigned j=y0;j<y1;j++){
                const U32 *line=back+(j*CY/d.height)*CX;
                for(unsigned i=x0;i<x1;i++){
                    U32 v=line[i*CX/d.width];
                    dst[j*d.stride+i]=d.format?v:((v&255)<<16)|(v&0xff00)|(v>>16);
                }
            }
        }
    }
    return true;
}
