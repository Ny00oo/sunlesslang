#include "raster3d.h"
#include <math.h>
#include <string.h>

typedef struct { double x,y,z,u,v; } Point3;
enum { NEAR_Z=10 };

bool raster_begin(Raster3D *r,uint32_t *pixels,const int *a){
    r->pixels=NULL;
    if(!pixels||a[0]<1||a[0]>R3_WIDTH||a[1]<1||a[1]>R3_HEIGHT||
       a[2]<15||a[2]>150) return false;
    r->width=a[0];r->height=a[1];
    r->x=a[3];r->y=a[4];r->z=a[5];
    const double rad=3.14159265358979323846/1800;
    double yaw=(a[6]%3600)*rad,pitch=(a[7]%3600)*rad;
    r->cy=cos(yaw);r->sy=sin(yaw);
    r->cp=cos(pitch);r->sp=sin(pitch);
    r->focal=0.5*r->height/tan(5*a[2]*rad);
    memset(r->depth,0,sizeof r->depth);
    r->pixels=pixels;
    return true;
}

// Inverse yaw, then inverse pitch. +Y up, +Z forward at yaw zero.
static Point3 view(const Raster3D *r,const int *p,bool uv){
    double x=p[0]-r->x,y=p[1]-r->y,z=p[2]-r->z;
    double forward=x*r->sy+z*r->cy;
    return (Point3){x*r->cy-z*r->sy,y*r->cp-forward*r->sp,y*r->sp+forward*r->cp,
                    uv?p[3]/1000.0:0,uv?p[4]/1000.0:0};
}

static Point3 project(const Raster3D *r,Point3 p){
    double inv=1/p.z;
    return (Point3){r->width*0.5+p.x*r->focal*inv,
                    r->height*0.5-p.y*r->focal*inv,inv,p.u*inv,p.v*inv};
}

static double edge3(Point3 a,Point3 b,double x,double y){
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}

static uint32_t shade3(uint32_t rgb,double light,double inv,uint32_t dst){
    double fog=fmin(0.94,fmax(0,(1/inv-750)/3900));
    double alpha=(rgb>>24)?(rgb>>24)/255.0:1.0;
    uint32_t result=0;
    for(int k=0;k<24;k+=8){
        double color=((rgb>>k)&255)*light*(1-fog)+((0xb1dfe8u>>k)&255)*fog;
        result|=(uint32_t)(color*alpha+((dst>>k)&255)*(1-alpha)+0.5)<<k;
    }
    return result;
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

static void fill3(Raster3D *r,Point3 a,Point3 b,Point3 c,uint32_t rgb,double light,const RasterTexture *tex){
    double area=edge3(a,b,c.x,c.y);
    if(area<=1e-8) return; // clockwise on screen, reject backs and degenerates
    // Clamp before converting to int, including extreme I32 inputs.
    double l=fmax(0,fmin(a.x,fmin(b.x,c.x))),u=fmin(r->width-1,fmax(a.x,fmax(b.x,c.x)));
    double t=fmax(0,fmin(a.y,fmin(b.y,c.y))),v=fmin(r->height-1,fmax(a.y,fmax(b.y,c.y)));
    if(l>u+0.5||t>v+0.5) return;
    for(int y=(int)t;y<=(int)v;y++){
        for(int x=(int)l;x<=(int)u;x++){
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
            uint32_t *dst=r->pixels+y*R3_WIDTH+x;
            *dst=shade3(color,light,inv,*dst);
        }
    }
}

static void triangle3(Raster3D *r,const int *a,const int *b,const int *c,uint32_t rgb,const RasterTexture *tex){
    Point3 p[]={view(r,a,tex!=NULL),view(r,b,tex!=NULL),view(r,c,tex!=NULL)},poly[4];
    int n=0;
    for(int i=0;i<3;i++){
        Point3 s=p[i],e=p[(i+1)%3];
        if(s.z>=NEAR_Z) poly[n++]=s;
        if((s.z<NEAR_Z)!=(e.z<NEAR_Z)){
            double k=(NEAR_Z-s.z)/(e.z-s.z);
            poly[n++]=(Point3){s.x+k*(e.x-s.x),s.y+k*(e.y-s.y),NEAR_Z,
                               s.u+k*(e.u-s.u),s.v+k*(e.v-s.v)};
        }
    }
    if(n<3) return;
    double x=b[0]-(double)a[0],y=b[1]-(double)a[1],z=b[2]-(double)a[2];
    double i=c[0]-(double)a[0],j=c[1]-(double)a[1],k=c[2]-(double)a[2];
    double nx=y*k-z*j,ny=z*i-x*k,nz=x*j-y*i;
    double norm=sqrt(nx*nx+ny*ny+nz*nz);
    if(norm==0) return;
    double sun=(-0.48*nx+0.8*ny-0.36*nz)/norm;
    double light=0.53+0.47*fmax(0,sun);
    for(int q=0;q<n;q++) poly[q]=project(r,poly[q]);
    for(int q=2;q<n;q++) fill3(r,poly[0],poly[q-1],poly[q],rgb,light,tex);
}

static bool face(Raster3D *r,const int *a,int vertices,const RasterTexture *tex){
    if(!r->pixels||(vertices!=3&&vertices!=4)) return false;
    int stride=tex?5:3;
    uint32_t color=(uint32_t)a[vertices*stride];
    triangle3(r,a,a+stride,a+2*stride,color,tex);
    if(vertices==4) triangle3(r,a,a+2*stride,a+3*stride,color,tex);
    return true;
}

bool raster_face(Raster3D *r,const int *a,int vertices){
    return face(r,a,vertices,NULL);
}

bool raster_uv(Raster3D *r,const int *a,int vertices,const RasterTexture *tex){
    if(!tex||!tex->rgba||tex->height<1||tex->width<1||tex->width>2097152/tex->height) return false;
    return face(r,a,vertices,tex);
}
