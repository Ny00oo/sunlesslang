#include "sls.h"
#include <stdlib.h>
#include <string.h>

typedef struct { const char *s; size_t pos, end; } Reader;

static void spaces(Reader *r){
    while(r->pos<r->end && (r->s[r->pos]==' ' || r->s[r->pos]=='\t')) r->pos++;
}

static int number(Reader *r, int *out){
    spaces(r);
    int v=0;
    size_t start=r->pos;
    while(r->pos<r->end){
        int digit=r->s[r->pos]-'0';
        if(digit<0 || digit>9) break;
        v=v*10+digit;
        if(v>SLS_SIDE_LIMIT) return 0;
        r->pos++;
    }
    *out=v;
    return r->pos>start;
}

static int color(Reader *r, uint8_t c[4]){
    spaces(r);
    if(r->end-r->pos!=9 || r->s[r->pos++]!='#') return 0;
    for(int i=0;i<8;i++){
        int x=r->s[r->pos++];
        if(x>='0' && x<='9') x-='0';
        else if(x>='A' && x<='F') x=x-'A'+10;
        else if(x>='a' && x<='f') x=x-'a'+10;
        else return 0;
        c[i/2]=(uint8_t)((i%2 ? c[i/2]*16 : 0)+x);
    }
    return 1;
}

static void paint(SlsImage *im,int x,int y,const uint8_t c[4]){
    uint8_t *p=im->rgba+4*((size_t)y*im->stride+x);
    sls_over(p,c);
}

void sls_over(uint8_t *p,const uint8_t c[4]){
    if(!c[3]) return;
    if(c[3]==255 || !p[3]){ memcpy(p,c,4); return; }
    unsigned a=c[3]*255u, b=p[3]*(255u-c[3]), sum=a+b;
    for(int i=0;i<3;i++) p[i]=(uint8_t)((a*c[i]+b*p[i]+sum/2)/sum);
    p[3]=(uint8_t)((sum+127)/255);
}

enum Op { CLEAR, PIXEL, RECT, LINE, CIRCLE, COUNT };

static void draw(SlsImage *im,int op,int x,int y,int u,int v,const uint8_t c[4]){
    int first=(int)im->first_row,end=im->end_row?(int)im->end_row:(int)im->height;
    if(op==CLEAR){
        for(int j=first;j<end;j++)
            for(unsigned i=0;i<im->width;i++) memcpy(im->rgba+4u*(j*im->stride+i),c,4);
    }else if(op==LINE){
        int dx=abs(u-x), dy=-abs(v-y), sx=x<u?1:-1, sy=y<v?1:-1;
        int err=dx+dy;
        for(;;){
            if(y>=first && y<end) paint(im,x,y,c);
            if(x==u && y==v) break;
            int twice=2*err;
            if(twice>=dy){ err+=dy; x+=sx; }
            if(twice<=dx){ err+=dx; y+=sy; }
        }
    }else if(op==CIRCLE){
        for(int j=first-y>-u?first-y:-u;j<=u && y+j<end;j++)
            for(int i=-u;i<=u;i++)
                if(i*i+j*j<=u*u) paint(im,x+i,y+j,c);
    }else{
        for(int j=first>y?first-y:0;j<v && y+j<end;j++)
            for(int i=0;i<u;i++) paint(im,x+i,y+j,c);
    }
}

#include "sls_art.h"

// Prefer the smallest maximum side, then the least padding, then a wider grid.
static int atlas_layout(SlsImage *im){
    SlsAtlas *a=&im->atlas;
    a->w=im->width;
    a->h=im->height;
    unsigned best=SLS_SIDE_LIMIT+1,area=0;
    for(unsigned cols=1;cols<=(a->count?a->count:1);cols++){
        unsigned rows=a->count?(a->count+cols-1)/cols:1;
        unsigned w=cols*a->w,h=rows*a->h,side=w>h?w:h;
        if(side>SLS_SIDE_LIMIT || side>best || (side==best && w*h>area)) continue;
        a->columns=cols;
        best=side;
        area=w*h;
    }
    if(!a->columns) return 0;
    im->stride=a->w*a->columns;
    im->bytes=4u*area;
    return 1;
}

static const char *record(Reader r,SlsImage *im,Art *art){
    static const char *const names[]={"clear","pixel","rect","line","circle"};
    static const int arity[]={0,2,4,4,3};
    spaces(&r);
    if(r.pos==r.end) return NULL;
    im->error_offset=r.pos;
    size_t start=r.pos;
    while(r.pos<r.end && r.s[r.pos]!=' ' && r.s[r.pos]!='\t') r.pos++;
    size_t n=r.pos-start;
    int a[4]={0,0,1,1};
    if(!im->height){
        if(n!=4 || memcmp(r.s+start,"SLS1",4) || !number(&r,a) ||
           !number(&r,a+1) || !a[0] || !a[1] || r.pos!=r.end) return "invalid SLS1 header";
        im->atlas.loop=1;
        im->width=a[0]; im->height=a[1]; im->bytes=4u*im->width*im->height;
        return NULL;
    }
    if(!art->replay){
        if(++im->commands>SLS_OP_LIMIT) return "command limit";
        SlsAtlas *atlas=&im->atlas;
        if(n==4 && !memcmp(r.s+start,"loop",4)){
            if(art->loop_set || atlas->count || art->drawn || !number(&r,a) ||
               a[0]>1 || r.pos!=r.end) return "invalid loop";
            art->loop_set=1;
            atlas->loop=(unsigned)a[0];
            return NULL;
        }
        if(n==5 && !memcmp(r.s+start,"frame",5)){
            if((!atlas->count && art->drawn) || atlas->count==SLS_FRAMES)
                return "invalid frame sequence";
            spaces(&r);
            unsigned ms=0;
            while(r.pos<r.end && r.s[r.pos]>='0' && r.s[r.pos]<='9'){
                ms=ms*10+(unsigned)(r.s[r.pos++]-'0');
                if(ms>60000) return "frame duration limit";
            }
            if(!ms || !number(&r,a) || !number(&r,a+1) || r.pos!=r.end ||
               (unsigned)a[0]>im->width || (unsigned)a[1]>im->height) return "invalid frame";
            atlas->frames[atlas->count++]=(SlsFrame){(uint16_t)ms,(uint16_t)a[0],(uint16_t)a[1]};
            atlas->duration+=ms;
            art->z=0;
            art->opacity=255;
            return NULL;
        }
        if(n==3 && !memcmp(r.s+start,"pal",3)){
            const char *key;
            if(art_token(&r,&key)!=1 || !art_key(*key)) return "invalid palette key";
            unsigned k=(unsigned char)*key;
            if(art->defined[k] || !color(&r,art->colors[k])) return "invalid palette entry";
            art->defined[k]=1;
            return NULL;
        }
        if(n==8 && !memcmp(r.s+start,"template",8)) return art_define(r,art);
        if(n==5 && !memcmp(r.s+start,"layer",5)){
            int z,opacity=255;
            if(!number(&r,&z) || z>=ART_LAYERS ||
               (r.pos<r.end && !number(&r,&opacity)) || opacity>255 || r.pos!=r.end)
                return "invalid layer";
            art->z=(unsigned)z;
            art->opacity=(unsigned)opacity;
            return NULL;
        }
        art->drawn=1;
        if(im->rgba){
            unsigned z=art->z;
            uint16_t index=(uint16_t)im->commands;
            art->records[index]=(ArtRecord){(uint16_t)start,(uint16_t)(r.end-1),0,(uint8_t)art->opacity,(uint8_t)(atlas->count?atlas->count-1:0)};
            if(art->tail[z]) art->records[art->tail[z]].next=index;
            else art->head[z]=index;
            art->tail[z]=index;
            return NULL;
        }
    }
    if(n==3 && !memcmp(r.s+start,"row",3)) return art_stamp(r,art,im,1);
    if(n==5 && !memcmp(r.s+start,"stamp",5)) return art_stamp(r,art,im,0);
    int op=0;
    while(op<COUNT && (strlen(names[op])!=n || memcmp(names[op],r.s+start,n))) op++;
    if(op==COUNT) return "unknown primitive";
    for(int i=0;i<arity[op];i++) if(!number(&r,a+i)) return "invalid argument";
    uint8_t c[4]={0};
    if(r.pos==r.end || (r.s[r.pos]!=' ' && r.s[r.pos]!='\t') || !art_color(&r,art,c))
        return "expected #RRGGBBAA or palette key";
    if(op==CLEAR && (art->z || art->opacity!=255)) return "clear requires base layer";
    c[3]=(uint8_t)((c[3]*art->opacity+127)/255);
    int x=a[0], y=a[1], u=a[2], v=a[3], w=(int)im->width, h=(int)im->height;
    if(x>=w || y>=h) return "origin outside image";
    unsigned cost=1;
    if(op==CLEAR) cost=w*h;
    if(op==RECT){
        if(!u || !v || x+u>w || y+v>h) return "invalid rectangle";
        cost=u*v;
    }
    if(op==LINE){
        if(u>=w || v>=h) return "endpoint outside image";
        int dx=abs(u-x),dy=abs(v-y);
        cost=1+(dx>dy?dx:dy);
    }
    if(op==CIRCLE){
        if(x<u || y<u || x+u>=w || y+u>=h) return "circle outside image";
        cost=(2*u+1)*(2*u+1);
    }
    if(cost>SLS_WORK_LIMIT-im->work) return "work limit";
    im->work+=cost;
    if(im->rgba) draw(im,op,x,y,u,v,c);
    return NULL;
}

static const char *parse(const char *data,size_t len,SlsImage *im,const char *(*poll)(void)){
    unsigned expected=im->width;
    size_t capacity=im->bytes;
    Art art={.opacity=255};
    size_t pos=len>=3 && !memcmp(data,"\xef\xbb\xbf",3)?3:0;
    while(pos<len){
        if((im->cancelled && im->cancelled(im->context)) || (poll && poll())) return "interrupted";
        size_t start=pos;
        while(pos<len && data[pos]!=';' && data[pos]!='\r' && data[pos]!='\n') pos++;
        size_t end=pos;
        while(end>start && (data[end-1]==' ' || data[end-1]=='\t')) end--;
        const char *error=record((Reader){data,start,end},im,&art);
        if(error) return error;
        if(pos<len) pos++;
    }
    if(!im->height) return "missing SLS1 header";
    if(art.loop_set && !im->atlas.count) return "loop requires frames";
    if(!atlas_layout(im)) return "atlas exceeds canvas limit";
    unsigned height=(unsigned)(im->bytes/(4u*im->stride));
    if(im->rgba && (capacity!=im->bytes || expected!=im->stride || im->end_row>height))
        return "invalid canvas";
    if(im->rgba){
        uint8_t *base=im->rgba;
        unsigned first=im->first_row,end=im->end_row?im->end_row:height;
        art.replay=1;
        for(unsigned z=0;z<ART_LAYERS;z++){
            art.z=z;
            for(unsigned k=art.head[z];k;k=art.records[k].next){
                if((im->cancelled && im->cancelled(im->context)) || (poll && poll())) return "interrupted";
                ArtRecord cmd=art.records[k];
                unsigned top=cmd.frame/im->atlas.columns*im->height;
                unsigned left=cmd.frame%im->atlas.columns*im->width;
                if(top>=end || top+im->height<=first) continue;
                im->first_row=first>top?first-top:0;
                im->end_row=end-top<im->height?end-top:im->height;
                im->rgba=base+4u*(top*im->stride+left);
                art.opacity=cmd.opacity;
                const char *error=record((Reader){data,cmd.start,(size_t)cmd.last+1},im,&art);
                im->rgba=base;
                if(error) return error;
            }
        }
        im->first_row=first;
        im->end_row=end;
    }
    im->width=im->stride;
    im->height=height;
    im->error_offset=0;
    return im->height ? NULL : "missing SLS1 header";
}

const char *sls_rows(const char *data,size_t len,SlsImage image,unsigned first,unsigned end,
                     int (*cancelled)(void *),void *context){
    if(!data || !image.rgba || first>=end || end>image.height || len>SLS_SOURCE_LIMIT ||
       image.width>SLS_SIDE_LIMIT || image.height>SLS_SIDE_LIMIT ||
       image.bytes!=4u*image.width*image.height) return "invalid band";
    SlsImage part={.width=image.width,.bytes=image.bytes,.rgba=image.rgba,
                   .first_row=first,.end_row=end,.cancelled=cancelled,.context=context};
    memset(part.rgba+4u*first*image.width,0,4u*(end-first)*image.width);
    return parse(data,len,&part,NULL);
}

const char *sls_probe(const char *data,size_t len,SlsImage *out){
    *out=(SlsImage){0};
    if(!data || len>SLS_SOURCE_LIMIT) return "invalid source or source limit";
    return parse(data,len,out,NULL);
}

const char *sls_decode(const char *data,size_t len,SlsImage *out){
    return sls_decode_checked(data,len,out,NULL);
}

const char *sls_decode_checked(const char *data,size_t len,SlsImage *out,
                               const char *(*poll)(void)){
    *out=(SlsImage){0};
    SlsImage probe={0};
    const char *error=sls_probe(data,len,&probe);
    if(error){ out->error_offset=probe.error_offset; return error; }
    out->width=probe.width;
    out->bytes=probe.bytes;
    out->rgba=calloc(1,probe.bytes);
    if(!out->rgba) return "allocation failed";
    error=parse(data,len,out,poll);
    if(error){ free(out->rgba); out->rgba=NULL; }
    return error;
}
