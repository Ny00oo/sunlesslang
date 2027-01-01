#include "watchdog.h"
#include "raster3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { double x,y,z,u,v; } Point3;
enum { NEAR_Z=10 };

void raster_end(Raster3D *r){
    r->solid=NULL;
    r->draw_failed=false;
    r->pixels=NULL;
    r->stride=0;
}

bool raster_begin(Raster3D *r,FrameSource source,const int *a){
    return raster_begin_profile(r,source,a,render_environment());
}

static bool option(const char *s,const char *value){
    return s&&strcmp(s,value)==0;
}

// Unrecognized settings fall back independently to the legacy profile.
RenderProfile render_profile(const char *scale,const char *lights,const char *shadows,const char *ui){
    return (RenderProfile){
        option(scale,"25")?25:option(scale,"50")?50:option(scale,"75")?75:100,
        option(lights,"off")?0:option(lights,"low")?2:R3_LIGHTS,
        option(ui,"125")?125:option(ui,"150")?150:option(ui,"200")?200:100,
        option(shadows,"off")?SHADOW_OFF:option(shadows,"sun")?SHADOW_SUN:SHADOW_FULL
    };
}

RenderProfile render_environment(void){
    return render_profile(getenv("SUNLESS_RENDER_SCALE"),getenv("SUNLESS_LIGHTS"),
                          getenv("SUNLESS_SHADOWS"),getenv("SUNLESS_UI_SCALE"));
}

bool raster_begin_profile(Raster3D *r,FrameSource source,const int *a,RenderProfile profile){
    raster_end(r);
    if(profile.scale<25||profile.scale>100||profile.lights<0||profile.lights>R3_LIGHTS||
       profile.shadows<SHADOW_OFF||profile.shadows>SHADOW_FULL) return false;
    r->profile=profile;
    r->submitted=0;
    r->lamps=r->shadowLamps=0;
    r->casting=r->shadows=false;
    if(a[0]<1||a[0]>R3_WIDTH||a[1]<1||a[1]>R3_HEIGHT||
       a[2]<15||a[2]>150) return false;
    FrameSurface target={0};
    if(!source.acquire||!source.acquire(source.context,&target)||!target.pixels||
       target.width<a[0]||target.height<a[1]||target.stride<target.width||
       (size_t)target.stride>SIZE_MAX/sizeof(uint32_t)/(size_t)target.height) return false;
    r->stride=target.stride;
    r->width=(a[0]*profile.scale+99)/100;
    r->height=(a[1]*profile.scale+99)/100;
    // Partition the logical viewport exactly once, including odd-sized edges.
    if(profile.scale!=100){
        for(int i=0;i<=r->width;i++) r->xedge[i]=i*a[0]/r->width;
        for(int i=0;i<=r->height;i++) r->yedge[i]=i*a[1]/r->height;
    }
    r->x=a[3];r->y=a[4];r->z=a[5];
    const double rad=3.14159265358979323846/1800;
    double yaw=(a[6]%3600)*rad,pitch=(a[7]%3600)*rad;
    r->cy=cos(yaw);r->sy=sin(yaw);
    r->cp=cos(pitch);r->sp=sin(pitch);
    r->focal=0.5*r->height/tan(5*a[2]*rad);
    r->focal_x=r->focal;
    if(r->width*a[1]!=r->height*a[0])
        r->focal_x*=((double)r->width*a[1])/(r->height*a[0]);
    if(r->width==R3_WIDTH) memset(r->depth,0,sizeof r->depth[0]*r->height);
    else for(int y=0;y<r->height;y++) memset(r->depth[y],0,sizeof(double)*r->width);
    r->pixels=target.pixels;
    return true;
}

// Inverse yaw, then inverse pitch. +Y up, +Z forward at yaw zero.
static Point3 view(const Raster3D *r,const int *p,bool uv){
    double x=p[0]-r->x,y=p[1]-r->y,z=p[2]-r->z;
    double forward=x*r->sy+z*r->cy;
    return (Point3){x*r->cy-z*r->sy,y*r->cp-forward*r->sp,y*r->sp+forward*r->cp,
                    uv?p[3]/1000.0:0,uv?p[4]/1000.0:0};
}

// Reject only when every corner lies outside the same plane. Camera
// visibility is irrelevant to shadow casters, including point-light maps.
bool raster_visible(const Raster3D *r,const int lo[3],const int hi[3]){
    if(!r->pixels) return false;
    if(r->casting) return true;
    unsigned common=31;
    for(int i=0;i<8;i++){
        int corner[]={i&1?hi[0]:lo[0],i&2?hi[1]:lo[1],i&4?hi[2]:lo[2]};
        Point3 v=view(r,corner,false);
        // Keep grazing boxes even at extreme I32 world coordinates.
        double x=v.x*r->focal_x,y=v.y*r->focal;
        double w=v.z*r->width*0.5+0.1,h=v.z*r->height*0.5+0.1;
        unsigned outside=(v.z<NEAR_Z-0.0001?1u:0u)|(x < -w?2u:0u)|(x>w?4u:0u)|
                         (y < -h?8u:0u)|(y>h?16u:0u);
        common&=outside;
        if(!common) return true;
    }
    return false;
}

static Point3 project(const Raster3D *r,Point3 p){
    double inv=1/p.z;
    return (Point3){r->width*0.5+p.x*r->focal_x*inv,
                    r->height*0.5-p.y*r->focal*inv,inv,p.u*inv,p.v*inv};
}

static double edge3(Point3 a,Point3 b,double x,double y){
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}

// Repeat even for negative coordinates. Clamp the rounding edge at 1.0.
static int texel(double coordinate,int size){
    int i=(int)((coordinate-floor(coordinate))*size);
    return i<size?i:size-1;
}

static uint32_t modulate(const RasterTexture *tex,double u,double v,uint32_t tint){
    int index=texel(v,tex->height)*tex->width+texel(u,tex->width);
    const unsigned char *sample=tex->rgba+4*index;
    uint32_t opacity=tint>>24;
    uint32_t alpha=(sample[3]*(opacity?opacity:255)+127)/255;
    uint32_t result=alpha<<24;
    for(int i=0;i<3;i++){
        int shift=(2-i)*8;
        result|=((sample[i]*((tint>>shift)&255u)+127)/255)<<shift;
    }
    return result;
}

bool raster_light(Raster3D *r,const int *a){
    if(!r->pixels||r->submitted>=R3_LIGHTS||a[3]<=0||a[4]<0||a[4]>0xffffff||
       a[5]<0||a[5]>400) return false;
    if(r->submitted++>=r->profile.lights) return true;
    PointLight3 *p=&r->lamp[r->lamps++];
    p->x=a[0];p->y=a[1];p->z=a[2];
    p->radius2=(double)a[3]*a[3];
    for(int k=0;k<3;k++) p->gain[k]=((a[4]>>(8*k))&255)*a[5]/25500.0;
    return true;
}

static RasterRound execute3;
enum { BAND_ROWS=32, BANDS=R3_MAP/BAND_ROWS };
_Static_assert(R3_MAP%BAND_ROWS==0,"whole shadow bands");

static void clear_shadow(void *ctx,unsigned task){
    Raster3D *r=ctx;
    if(task<BANDS){
        int first=(int)task*BAND_ROWS;
        for(int y=first;y<first+BAND_ROWS;y++)
            for(int x=0;x<R3_MAP;x++) r->map.height[y][x]=-INFINITY;
    }else{
        unsigned side=task-BANDS;
        memset(r->lamp[side/6].cube[side%6],0,sizeof r->lamp[0].cube[0]);
    }
}

bool raster_shadow_begin(Raster3D *r,const int *a){
    if(!r->pixels||r->casting||a[2]<1) return false;
    Shadow3 *m=&r->map;
    m->cx=a[0];m->cz=a[1];m->scale=(double)R3_MAP/a[2];
    m->dx=a[3]*0.001;m->dz=a[4]*0.001;
    m->sunY=1/sqrt(1+m->dx*m->dx+m->dz*m->dz);
    // Snapshot the lights before the first caster. Later lights are unshadowed.
    r->shadowLamps=r->profile.shadows==SHADOW_FULL?r->lamps:0;
    if(r->profile.shadows!=SHADOW_OFF){
        unsigned tasks=BANDS+6*r->shadowLamps;
        if(execute3) execute3(clear_shadow,r,tasks);
        else for(unsigned i=0;i<tasks;i++) clear_shadow(r,i);
    }
    r->casting=true;
    r->shadows=false;
    return true;
}

bool raster_shadow_end(Raster3D *r){
    if(!r->pixels||!r->casting) return false;
    r->casting=false;
    r->shadows=true;
    return true;
}

// The orthographic light coordinates are invariant along (dx,-1,dz).
// Store the highest caster on each ray, even when outside the camera.
static Point3 shadow_vertex(const Shadow3 *m,const int *p,bool uv){
    return (Point3){R3_MAP*0.5+(p[0]-m->cx+m->dx*p[1])*m->scale,
                    R3_MAP*0.5+(p[2]-m->cz+m->dz*p[1])*m->scale,
                    p[1],uv?p[3]*0.001:0,uv?p[4]*0.001:0};
}

static void cast3(Shadow3 *m,const int *p,const int *q,const int *s,uint32_t rgb,const RasterTexture *tex,int band){
    Point3 a=shadow_vertex(m,p,tex!=NULL),b=shadow_vertex(m,q,tex!=NULL),c=shadow_vertex(m,s,tex!=NULL);
    double area=edge3(a,b,c.x,c.y);
    if(fabs(area)<1e-8||((rgb>>24)&&(rgb>>24)<128)) return;
    double left=fmax(0,fmin(a.x,fmin(b.x,c.x))),right=fmin(R3_MAP-1,fmax(a.x,fmax(b.x,c.x)));
    double top=fmax(0,fmin(a.y,fmin(b.y,c.y))),bottom=fmin(R3_MAP-1,fmax(a.y,fmax(b.y,c.y)));
    if(left>right+0.5||top>bottom+0.5) return;
    if(band>=0){
        top=fmax(top,band*BAND_ROWS);
        bottom=fmin(bottom,(band+1)*BAND_ROWS-1);
    }
    for(int y=(int)top;y<=(int)bottom;y++){
        if(band<0&&(y&15)==0&&watch_poll()) return;
        for(int x=(int)left;x<=(int)right;x++){
            double wa=edge3(b,c,x+0.5,y+0.5)/area,wb=edge3(c,a,x+0.5,y+0.5)/area;
            double wc=1-wa-wb;
            if(wa<0||wb<0||wc<0) continue;
            double h=wa*a.z+wb*b.z+wc*c.z;
            if(h<=m->height[y][x]) continue;
            if(tex&&(modulate(tex,wa*a.u+wb*b.u+wc*c.u,wa*a.v+wb*b.v+wc*c.v,rgb)>>24)<128) continue;
            m->height[y][x]=(float)h;
        }
    }
}

// Bilinear comparison filtering softens the edge without averaging unrelated depths.
static double occlusion(const Shadow3 *m,double x,double y,double z,double sun){
    double u=R3_MAP*0.5-0.5+(x-m->cx+m->dx*y)*m->scale;
    double v=R3_MAP*0.5-0.5+(z-m->cz+m->dz*y)*m->scale;
    if(u<0||v<0||u>=R3_MAP-1||v>=R3_MAP-1) return 0;
    int i=(int)u,j=(int)v;
    double fx=u-i,fy=v-j;
    double bias=(0.65+1.5*(1-sun))/m->scale;
    double test=y+bias;
    const float *a=m->height[j]+i,*b=m->height[j+1]+i;
    return (1-fy)*((1-fx)*(a[0]>test)+fx*(a[1]>test))+
               fy*((1-fx)*(b[0]>test)+fx*(b[1]>test));
}

// All six faces use the next two cyclic axes for U,V. The one-texel
// guard band lets the four comparison taps straddle a cube edge.
enum { CUBE_HALF=R3_CUBE/2, CUBE_FOCAL=CUBE_HALF-1 };

static double point_visibility(const PointLight3 *p,double x,double y,double z,double cosine){
    double d[]={x,y,z};
    int axis=fabs(y)>fabs(x)?1:0;
    if(fabs(z)>fabs(d[axis])) axis=2;
    int face=2*axis+(d[axis]<0);
    double depth=fabs(d[axis]);
    if(depth<=1) return 1;
    double u=CUBE_HALF-0.5+CUBE_FOCAL*d[(axis+1)%3]/depth;
    double v=CUBE_HALF-0.5+CUBE_FOCAL*d[(axis+2)%3]/depth;
    int i=(int)u,j=(int)v;
    double fx=u-i,fy=v-j;
    // Bias scales with the projected footprint, especially at grazing angles.
    double bias=depth*(0.6+1.6*(1-cosine))/CUBE_FOCAL;
    double limit=1/(depth-bias);
    const float *a=p->cube[face][j]+i,*b=p->cube[face][j+1]+i;
    return (1-fy)*((1-fx)*(a[0]<=limit)+fx*(a[1]<=limit))+
               fy*((1-fx)*(b[0]<=limit)+fx*(b[1]<=limit));
}

static void cube_triangle(float map[][R3_CUBE],Point3 a,Point3 b,Point3 c,
                          uint32_t rgb,const RasterTexture *tex,bool poll){
    double area=edge3(a,b,c.x,c.y);
    if(fabs(area)<1e-8) return;
    double left=fmax(0,fmin(a.x,fmin(b.x,c.x))),right=fmin(R3_CUBE-1,fmax(a.x,fmax(b.x,c.x)));
    double top=fmax(0,fmin(a.y,fmin(b.y,c.y))),bottom=fmin(R3_CUBE-1,fmax(a.y,fmax(b.y,c.y)));
    if(left>right+0.5||top>bottom+0.5) return;
    for(int y=(int)top;y<=(int)bottom;y++){
        if(poll&&(y&15)==0&&watch_poll()) return;
        for(int x=(int)left;x<=(int)right;x++){
            double wa=edge3(b,c,x+0.5,y+0.5)/area,wb=edge3(c,a,x+0.5,y+0.5)/area;
            double wc=1-wa-wb;
            if(wa < -1e-9||wb < -1e-9||wc < -1e-9) continue;
            double inv=wa*a.z+wb*b.z+wc*c.z;
            if(inv<=map[y][x]) continue;
            if(tex){
                double u=(wa*a.u+wb*b.u+wc*c.u)/inv;
                double v=(wa*a.v+wb*b.v+wc*c.v)/inv;
                if((modulate(tex,u,v,rgb)>>24)<128) continue;
            }
            map[y][x]=(float)inv;
        }
    }
}

// Clip before dividing. Camera and cube passes interpolate raw UVs here.
static int clip_near(const Point3 p[3],Point3 poly[4],double nearZ){
    int n=0;
    for(int i=0;i<3;i++){
        Point3 s=p[i],e=p[(i+1)%3];
        if(s.z>=nearZ) poly[n++]=s;
        if((s.z<nearZ)!=(e.z<nearZ)){
            double k=(nearZ-s.z)/(e.z-s.z);
            poly[n++]=(Point3){s.x+k*(e.x-s.x),s.y+k*(e.y-s.y),nearZ,
                               s.u+k*(e.u-s.u),s.v+k*(e.v-s.v)};
        }
    }
    return n;
}

static void cast_point(PointLight3 *p,const int *a,const int *b,const int *c,
                       uint32_t rgb,const RasterTexture *tex,int side){
    const int *vertex[]={a,b,c};
    double d[3][3],origin[]={p->x,p->y,p->z},distance2=0;
    for(int axis=0;axis<3;axis++){
        for(int j=0;j<3;j++) d[j][axis]=vertex[j][axis]-origin[axis];
        double lo=fmin(d[0][axis],fmin(d[1][axis],d[2][axis]));
        double hi=fmax(d[0][axis],fmax(d[1][axis],d[2][axis]));
        double gap=fmax(0,fmax(lo,-hi));
        distance2+=gap*gap;
    }
    if(distance2>=p->radius2) return;
    for(int face=side<0?0:side;face<(side<0?6:side+1);face++){
        int axis=face/2;
        Point3 tri[3],poly[4];
        int outside=31;
        for(int j=0;j<3;j++){
            double x=d[j][(axis+1)%3],y=d[j][(axis+2)%3],z=d[j][axis]*(face%2?-1:1);
            double bound=z*CUBE_HALF/CUBE_FOCAL;
            outside&=(z<1?1:0)|(x>bound?2:0)|(x<-bound?4:0)|(y>bound?8:0)|(y<-bound?16:0);
            tri[j]=(Point3){x,y,z,tex?vertex[j][3]*0.001:0,tex?vertex[j][4]*0.001:0};
        }
        if(outside) continue;
        int n=clip_near(tri,poly,1);
        for(int j=0;j<n;j++){
            Point3 v=poly[j];
            double inv=1/v.z;
            poly[j]=(Point3){CUBE_HALF+CUBE_FOCAL*v.x*inv,CUBE_HALF+CUBE_FOCAL*v.y*inv,
                             inv,v.u*inv,v.v*inv};
        }
        for(int j=2;j<n;j++) cube_triangle(p->cube[face],poly[0],poly[j-1],poly[j],rgb,tex,side<0);
    }
}

// Each task owns a complete cube face or non-overlapping sun-map rows.
// Replay the same bounded input in order, never touching the VM watchdog here.
typedef struct {
    Raster3D *r;
    const RasterTexture *tex;
    const int *records;
    int count;
} ShadowBatch;

static void shadow_task(void *ctx,unsigned task){
    const ShadowBatch *batch=ctx;
    Raster3D *r=batch->r;
    int stride=batch->tex?5:3;
    for(int i=0;i<batch->count;i++){
        const int *a=batch->records+16*i,*b=a+stride,*c=b+stride;
        uint32_t rgb=(uint32_t)a[3*stride];
        if((rgb>>24)&&(rgb>>24)<128) continue;
        if(task<BANDS) cast3(&r->map,a,b,c,rgb,batch->tex,(int)task);
        else{
            unsigned side=task-BANDS;
            cast_point(&r->lamp[side/6],a,b,c,rgb,batch->tex,(int)(side%6));
        }
    }
}

static bool shadow_batch(Raster3D *r,const int *records,int count,const RasterTexture *tex){
    if(watch_poll()) return false;
    if(r->profile.shadows==SHADOW_OFF) return true;
    ShadowBatch batch={r,tex,records,count};
    execute3(shadow_task,&batch,BANDS+6*r->shadowLamps);
    return !watch_poll();
}

typedef struct { double x,y,z,sun; } Normal3;
static uint32_t shade3(const Raster3D *r,int sx,int sy,Normal3 n,uint32_t rgb,double inv,uint32_t dst){
    double depth=1/inv;
    double fog=(depth-750)/3900;
    fog=fog<0?0:fog>0.94?0.94:fog;
    double alpha=(rgb>>24)?(rgb>>24)/255.0:1.0;
    double light=0.53+0.47*n.sun,local[3]={0};
    bool occlude=r->shadows&&r->profile.shadows!=SHADOW_OFF;
    if(r->lamps||occlude){
        // Undo view and projection only for samples that passed the depth test.
        double side=(sx+0.5-r->width*0.5)*depth/r->focal_x;
        double up=(r->height*0.5-sy-0.5)*depth/r->focal;
        double forward=depth*r->cp-up*r->sp;
        double x=r->x+side*r->cy+forward*r->sy;
        double y=r->y+up*r->cp+depth*r->sp;
        double z=r->z-side*r->sy+forward*r->cy;
        if(occlude&&n.sun>0) light-=0.47*n.sun*occlusion(&r->map,x,y,z,n.sun);
        for(int i=0;i<r->lamps;i++){
            const PointLight3 *p=&r->lamp[i];
            double dx=p->x-x,dy=p->y-y,dz=p->z-z;
            double d2=dx*dx+dy*dy+dz*dz;
            if(d2>=p->radius2) continue;
            double dot=n.x*dx+n.y*dy+n.z*dz;
            if(dot<=0) continue;
            double fade=1-d2/p->radius2;
            double cosine=dot/sqrt(d2);
            double power=fade*fade*cosine;
            if(i<r->shadowLamps) power*=point_visibility(p,-dx,-dy,-dz,cosine);
            for(int k=0;k<3;k++) local[k]+=power*p->gain[k];
        }
    }
    uint32_t result=0;
    for(int k=0;k<24;k+=8){
        double lit=((rgb>>k)&255)*(light+local[k/8]);
        lit=lit<255?lit:255;
        double color=lit*(1-fog)+((0xb1dfe8u>>k)&255)*fog;
        if(alpha!=1) color=color*alpha+((dst>>k)&255)*(1-alpha);
        result|=(uint32_t)(color+0.5)<<k;
    }
    return result;
}

typedef struct {
    Point3 a,b,c;
    Normal3 normal;
    uint32_t rgb;
    double area;
    int left,top,right,bottom;
} Tri3;

static void setup3(const Raster3D *r,Point3 a,Point3 b,Point3 c,uint32_t rgb,
                   Normal3 normal,Tri3 *out){
    double area=edge3(a,b,c.x,c.y);
    if(area<=1e-8) return; // clockwise on screen, reject backs and degenerates
    // Clamp before converting to int, including extreme I32 inputs.
    double l=fmax(0,fmin(a.x,fmin(b.x,c.x))),u=fmin(r->width-1,fmax(a.x,fmax(b.x,c.x)));
    double t=fmax(0,fmin(a.y,fmin(b.y,c.y))),v=fmin(r->height-1,fmax(a.y,fmax(b.y,c.y)));
    if(l>u+0.5||t>v+0.5) return;
    *out=(Tri3){a,b,c,normal,rgb,area,(int)l,(int)t,(int)u+1,(int)v+1};
}

static void pixels3(Raster3D *r,const Tri3 *f,const RasterTexture *tex,
                    int left,int top,int right,int bottom,bool poll){
    Point3 a=f->a,b=f->b,c=f->c;
    double area=f->area;
    uint32_t rgb=f->rgb;
    Normal3 normal=f->normal;
    for(int y=top;y<bottom;y++){
        if(poll&&(y&15)==0&&watch_poll()) return;
        for(int x=left;x<right;x++){
            double wa=edge3(b,c,x+0.5,y+0.5),wb=edge3(c,a,x+0.5,y+0.5);
            double wc=edge3(a,b,x+0.5,y+0.5);
            if(wa<0||wb<0||wc<0) continue;
            double inv=(wa*a.z+wb*b.z+wc*c.z)/area;
            if(inv<=r->depth[y][x]) continue;
            uint32_t color=rgb;
            if(tex){
                // Interpolate U/Z, V/Z and 1/Z in screen space, then divide.
                double divisor=inv*area;
                double uCoord=(wa*a.u+wb*b.u+wc*c.u)/divisor;
                double vCoord=(wa*a.v+wb*b.v+wc*c.v)/divisor;
                color=modulate(tex,uCoord,vCoord,rgb);
                if(!(color>>24)) continue; // cutouts must not occlude later geometry
            }
            r->depth[y][x]=inv;
            if(r->profile.scale==100){
                uint32_t *dst=r->pixels+(size_t)y*r->stride+x;
                *dst=shade3(r,x,y,normal,color,inv,*dst);
                continue;
            }
            // Write immediately to preserve mixed 2D/3D order. Translucent
            // fragments must blend with each individual background pixel.
            bool opaque=!(color>>24)||(color>>24)==255;
            uint32_t solid=opaque?shade3(r,x,y,normal,color,inv,0):0;
            for(int j=r->yedge[y];j<r->yedge[y+1];j++){
                uint32_t *row=r->pixels+(size_t)j*r->stride;
                for(int i=r->xedge[x];i<r->xedge[x+1];i++)
                    row[i]=opaque?solid:shade3(r,x,y,normal,color,inv,row[i]);
            }
        }
    }
}

static void prepare3(const Raster3D *r,const int *a,const int *b,const int *c,
                     uint32_t rgb,const RasterTexture *tex,Tri3 *out){
    Point3 p[]={view(r,a,tex!=NULL),view(r,b,tex!=NULL),view(r,c,tex!=NULL)},poly[4];
    int n=clip_near(p,poly,NEAR_Z);
    if(n<3) return;
    double x=b[0]-(double)a[0],y=b[1]-(double)a[1],z=b[2]-(double)a[2];
    double i=c[0]-(double)a[0],j=c[1]-(double)a[1],k=c[2]-(double)a[2];
    double nx=y*k-z*j,ny=z*i-x*k,nz=x*j-y*i;
    double norm=sqrt(nx*nx+ny*ny+nz*nz);
    if(norm==0) return;
    double sun=(-0.48*nx+0.8*ny-0.36*nz)/norm;
    if(r->shadows) sun=(ny-r->map.dx*nx-r->map.dz*nz)*r->map.sunY/norm;
    Normal3 normal={nx/norm,ny/norm,nz/norm,fmax(0,sun)};
    for(int q=0;q<n;q++) poly[q]=project(r,poly[q]);
    for(int q=2;q<n;q++) setup3(r,poly[0],poly[q-1],poly[q],rgb,normal,out+q-2);
}

// A near-plane clip produces at most two triangles per input. Each worker
// prepares a private pair. The owner bins pairs in submission order.
enum { BLOCK=64, NCOL=(R3_WIDTH+BLOCK-1)/BLOCK,
       NTILE=NCOL*((R3_HEIGHT+BLOCK-1)/BLOCK) };
_Static_assert(NTILE<=256&&2*R3_BATCH<=255,"3D bin indices must fit one byte");
typedef struct {
    unsigned char count,indices[2*R3_BATCH];
} Bin3;
typedef struct {
    Raster3D *target;
    const RasterTexture *tex;
    const int *input;
    Tri3 triangles[2*R3_BATCH];
    Bin3 bins[NTILE];
    unsigned char visible[NTILE];
} Batch3;


void raster3_executor(RasterRound round){execute3=round;}

static void geometry3(void *context,unsigned i){
    Batch3 *batch=context;
    const int *a=batch->input+16*i;
    int stride=batch->tex?5:3;
    prepare3(batch->target,a,a+stride,a+2*stride,(uint32_t)a[3*stride],
             batch->tex,batch->triangles+2*i);
}

static void tile3(void *context,unsigned i){
    const Batch3 *batch=context;
    unsigned index=batch->visible[i];
    int x=(int)(index%NCOL)*BLOCK,y=(int)(index/NCOL)*BLOCK;
    const Bin3 *bin=batch->bins+index;
    for(int j=0;j<bin->count;j++){
        const Tri3 *f=batch->triangles+bin->indices[j];
        pixels3(batch->target,f,batch->tex,
                f->left>x?f->left:x,f->top>y?f->top:y,
                f->right<x+BLOCK?f->right:x+BLOCK,
                f->bottom<y+BLOCK?f->bottom:y+BLOCK,false);
    }
}

static bool paint3(Batch3 *batch,int count){
    int visible=0;
    for(int i=0;i<2*count;i++){
        const Tri3 *f=batch->triangles+i;
        if(!f->area) continue;
        for(int y=f->top/BLOCK;y<=(f->bottom-1)/BLOCK;y++){
            for(int x=f->left/BLOCK;x<=(f->right-1)/BLOCK;x++){
                int index=y*NCOL+x;
                Bin3 *bin=&batch->bins[index];
                if(!bin->count) batch->visible[visible++]=(unsigned char)index;
                bin->indices[bin->count++]=(unsigned char)i;
            }
        }
    }
    if(watch_poll()) return false;
    if(visible) execute3(tile3,batch,(unsigned)visible);
    return !watch_poll();
}

static void triangle3(Raster3D *r,const int *a,const int *b,const int *c,uint32_t rgb,const RasterTexture *tex){
    if(r->casting){
        if(r->profile.shadows==SHADOW_OFF) return;
        if((rgb>>24)&&(rgb>>24)<128) return;
        if(execute3){
            int record[16],stride=tex?5:3;
            memcpy(record,a,stride*sizeof(int));
            memcpy(record+stride,b,stride*sizeof(int));
            memcpy(record+2*stride,c,stride*sizeof(int));
            record[3*stride]=(int)rgb;
            if(!shadow_batch(r,record,1,tex)) r->draw_failed=true;
            return;
        }
        cast3(&r->map,a,b,c,rgb,tex,-1);
        for(int i=0;i<r->shadowLamps;i++) cast_point(&r->lamp[i],a,b,c,rgb,tex,-1);
        return;
    }
    Tri3 pair[2]={0};
    prepare3(r,a,b,c,rgb,tex,pair);
    for(int i=0;i<2;i++){
        const Tri3 *f=pair+i;
        if(!f->area) continue;
        if(r->solid){
            const double xyz[]={f->a.x,f->a.y,f->a.z,f->b.x,f->b.y,f->b.z,f->c.x,f->c.y,f->c.z};
            if(!r->solid(xyz,rgb,f->normal.sun)) r->draw_failed=true;
        }else if(execute3&&(f->right-f->left)*(f->bottom-f->top)>=(r->lamps||r->shadows?4096:16384)){
            Batch3 batch={.target=r,.tex=tex};
            batch.triangles[0]=*f;
            if(!paint3(&batch,1)) return;
        }else pixels3(r,f,tex,f->left,f->top,f->right,f->bottom,true);
    }
}

static bool face(Raster3D *r,const int *a,int vertices,const RasterTexture *tex){
    if(!r->pixels||(vertices!=3&&vertices!=4)) return false;
    int stride=tex?5:3;
    uint32_t color=(uint32_t)a[vertices*stride];
    unsigned alpha=color>>24;
    if(r->solid&&(tex||r->lamps||r->casting||r->shadows||(alpha&&alpha<255))){
        if(!r->solid(NULL,0,0)) return false;
        r->solid=NULL;
    }
    triangle3(r,a,a+stride,a+2*stride,color,tex);
    if(watch_poll()) return false;
    if(vertices==4) triangle3(r,a,a+2*stride,a+3*stride,color,tex);
    return !r->draw_failed&&!watch_poll();
}

bool raster_face(Raster3D *r,const int *a,int vertices){
    return face(r,a,vertices,NULL);
}

bool raster_uv(Raster3D *r,const int *a,int vertices,const RasterTexture *tex){
    if(!tex||!tex->rgba||tex->height<1||tex->width<1||tex->width>2097152/tex->height) return false;
    return face(r,a,vertices,tex);
}

bool raster_batch3(Raster3D *r,const int *records,int count,const RasterTexture *tex){
    if(!r->pixels||!records||count<1||count>R3_BATCH) return false;
    if(tex&&(!tex->rgba||tex->height<1||tex->width<1||tex->width>2097152/tex->height)) return false;
    if(execute3&&r->casting&&!r->solid) return shadow_batch(r,records,count,tex);
    if(!execute3||r->solid||r->casting||count<4){
        for(int i=0;i<count;i++) if(!face(r,records+16*i,3,tex)) return false;
        return true;
    }
    Batch3 batch={.target=r,.tex=tex,.input=records};
    execute3(geometry3,&batch,(unsigned)count);
    return paint3(&batch,count)&&!r->draw_failed;
}
