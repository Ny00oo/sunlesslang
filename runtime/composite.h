// Owner-only mutable canvas. Sources are immutable VM-lifetime sprite names.
// Keep pixels first so the existing 2D and UV paths can borrow the same bytes.
enum { PARTS=32 };
typedef struct {
    int source; // sprite index + 1, zero for an empty slot
    int frame,x,y,w,h,z,turn,flip;
} Part;
typedef struct { int dirty; Part parts[PARTS]; } Composition;

static Composition *composition(Resource *r){
    return (Composition *)(void *)(r->owned+4u*r->width*r->height);
}

#include "skeleton.h"

static Resource *new_mutable(ResourceKind kind,int w,int h,size_t bytes){
    if(serial>=INT32_MAX) return NULL;
    if(!make_room((int)bytes)) return 0;
    Resource *r=NULL;
    for(int i=0;i<SLOTS;i++) if(!slots[i].refs && !slots[i].idle && !slots[i].pinned){
        r=&slots[i];
        break;
    }
    if(!r) r=evict();
    if(!r) return 0;
    while(!vm_reserve(bytes)) if(!evict()) return 0;
    unsigned char *data=calloc(1,bytes);
    if(!data){ vm_unreserve(bytes); return 0; }
    *r=(Resource){.kind=kind,.width=w,.height=h,.bytes=bytes,.owned=data,
                  .handle=(int)++serial,.refs=1,.claimed=1};
    active++;
    used+=(int)bytes;
    pf_memory(used,stream.cached);
    return r;
}

static int new_composite(int w,int h){
    if(w<1 || h<1 || w>SLS_SIDE_LIMIT || h>SLS_SIDE_LIMIT || serial>=INT32_MAX) return 0;
    size_t bytes=4u*w*h+sizeof(Composition);
    Resource *r=new_mutable(COMPOSITE,w,h,bytes);
    return r?r->handle:0;
}


static int change_part(ApiId op,const Value *p){
    Resource *r=resource_lookup((int)p[0].i);
    if(!r || r->kind!=COMPOSITE || (unsigned)p[1].i>=PARTS) return 0;
    Composition *c=composition(r);
    Part *old=&c->parts[p[1].i];
    Part next=*old;
    if(op==API_console_resources_RemovePart){
        if(!old->source) return 0;
        next=(Part){0};
        if(r->rig){
            Rig *rig=r->rig;
            rig->links[p[1].i]=(Binding){0};
            rig->controlled=false;
            rig->clip=NULL;
        }
    }else{
        if(op==API_console_resources_SetPart){
            int index=sprite_index((const char *)payload(p[10]));
            if(index<0) return 0;
            next=(Part){index+1,(int)p[2].i,(int)p[3].i,(int)p[4].i,(int)p[5].i,
                        (int)p[6].i,(int)p[7].i,(int)p[8].i,(int)p[9].i};
            if(next.w<1 || next.w>SLS_SIDE_LIMIT || next.h<1 || next.h>SLS_SIDE_LIMIT ||
               next.turn<0 || next.turn>270 || next.turn%90 || (unsigned)next.flip>3) return 0;
        }else{
            if(!old->source) return 0;
            next.frame=(int)p[2].i;
            if(next.frame==old->frame) return 1;
        }
        const SlsAtlas *a=&sprites[next.source-1].atlas;
        if((unsigned)next.frame>=(a->count?a->count:1)) return 0;
    }
    *old=next;
    c->dirty=1;
    return 1;
}

static bool paint_part(Resource *r,const Part *p){
    int index=p->source-1;
    const SlsAtlas *a=&sprites[index].atlas;
    const Resource *src=sprites[index].texture;
    const unsigned char *data=mesh_bytes(src);
    int w=(int)a->w,h=(int)a->h;
    int u=p->frame%(int)a->columns*w,v=p->frame/(int)a->columns*h;
    int swap=p->turn==90 || p->turn==270;
    int64_t x=p->x,y=p->y;
    if(a->count){
        int px=a->frames[p->frame].x,py=a->frames[p->frame].y;
        if(p->flip&1) px=w-px;
        if(p->flip&2) py=h-py;
        if(p->turn==90 || p->turn==180) py=h-py;
        if(p->turn==180 || p->turn==270) px=w-px;
        x-=(swap?py:px)*p->w/(swap?h:w);
        y-=(swap?px:py)*p->h/(swap?w:h);
    }
    // Inverse mapping samples destination pixel centers. Clip the transformed
    // rectangle in floating point before narrowing even extreme guest offsets.
    int64_t left=x,top=y;
    double cx=0,cy=0;
    const Bone *bone=NULL;
    Rig *rig=r->rig;
    if(rig){
        Binding link=rig->links[p-composition(r)->parts];
        if(link.bone){
            bone=&rig->bones[link.bone-1];
            left-=link.px;
            top-=link.py;
        }
    }
    int l,t,right,bottom;
    if(bone){
        double mx=(double)left+p->w*0.5,my=(double)top+p->h*0.5;
        cx=bone->x+bone->c*mx-bone->s*my;
        cy=bone->y+bone->s*mx+bone->c*my;
        double rx=(fabs(bone->c)*p->w+fabs(bone->s)*p->h)*0.5;
        double ry=(fabs(bone->s)*p->w+fabs(bone->c)*p->h)*0.5;
        if(cx+rx<=0 || cy+ry<=0 || cx-rx>=r->width || cy-ry>=r->height) return true;
        l=(int)fmax(0,floor(cx-rx));
        t=(int)fmax(0,floor(cy-ry));
        right=(int)fmin(r->width,ceil(cx+rx));
        bottom=(int)fmin(r->height,ceil(cy+ry));
        int extra=(right-l)*(bottom-t)-p->w*p->h;
        if(extra>0 && watch_native_many((unsigned)(extra+255)/256)) return false;
    }else{
        if(x>=r->width || y>=r->height || x+p->w<=0 || y+p->h<=0) return true;
        l=x<0?0:(int)x;
        t=y<0?0:(int)y;
        right=x+p->w>r->width?r->width:(int)x+p->w;
        bottom=y+p->h>r->height?r->height:(int)y+p->h;
    }
    for(int dy=t;dy<bottom;dy++){
        if(!(dy%16) && watch_poll()) return false;
        for(int dx=l;dx<right;dx++){
            int i,j;
            if(bone){
                double a=dx+0.5-cx,b=dy+0.5-cy;
                i=(int)floor(bone->c*a+bone->s*b+p->w*0.5);
                j=(int)floor(bone->c*b-bone->s*a+p->h*0.5);
                if((unsigned)i>=(unsigned)p->w || (unsigned)j>=(unsigned)p->h) continue;
            }else{
                i=dx-(int)x;
                j=dy-(int)y;
            }
            int sx=swap?j*w/p->h:i*w/p->w;
            int sy=swap?i*h/p->w:j*h/p->h;
            if(p->turn==180 || p->turn==270) sx=w-1-sx;
            if(p->turn==90 || p->turn==180) sy=h-1-sy;
            if(p->flip&1) sx=w-1-sx;
            if(p->flip&2) sy=h-1-sy;
            sls_over(r->owned+4*(dy*r->width+dx),
                     data+4*((v+sy)*src->width+u+sx));
        }
    }
    return true;
}

static bool ready_texture(Resource *r){
    if(!r) return false;
    if(r->kind!=COMPOSITE) return r->kind==TEXTURE;
    Composition *c=composition(r);
    if(!c->dirty) return true;
    const Part *order[PARTS];
    int count=0;
    unsigned work=(unsigned)r->width*r->height;
    for(int i=0;i<PARTS;i++){
        const Part *p=&c->parts[i];
        if(!p->source) continue;
        work+=(unsigned)p->w*p->h;
        int j=count++;
        while(j && order[j-1]->z>p->z){ order[j]=order[j-1]; j--; }
        order[j]=p;
    }
    if(watch_native_many((work+255)/256)) return false;
    memset(r->owned,0,4u*r->width*r->height);
    for(int i=0;i<count;i++) if(!paint_part(r,order[i])) return false;
    c->dirty=0;
    return true;
}

static int composite_pixel(const Value *p){
    Resource *r=resource_lookup((int)p[0].i);
    if(!r || r->kind!=COMPOSITE || p[1].i<0 || p[1].i>=r->width ||
       p[2].i<0 || p[2].i>=r->height || (unsigned)p[3].i>3 || !ready_texture(r)) return -1;
    return r->owned[4*(p[2].i*r->width+p[1].i)+p[3].i];
}
