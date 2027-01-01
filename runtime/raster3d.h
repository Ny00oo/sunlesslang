#ifndef SUNLESS_RASTER3D_H
#define SUNLESS_RASTER3D_H
#include "raster2d.h"
#include <stdbool.h>

// Top-down RGB target. The caller owns the pixels for the duration of a pass.
enum { R3_WIDTH=600, R3_HEIGHT=400, R3_LIGHTS=8, R3_MAP=768, R3_CUBE=128 };
typedef struct {
    double x,y,z,radius2,gain[3];
    float cube[6][R3_CUBE][R3_CUBE]; // reciprocal axial depth, zero = empty
} PointLight3;
typedef struct {
    double cx,cz,scale,dx,dz,sunY;
    float height[R3_MAP][R3_MAP];
} Shadow3;
typedef enum { SHADOW_OFF, SHADOW_SUN, SHADOW_FULL } ShadowMode;
typedef struct {
    int scale; // percentage of the requested 3D viewport along each axis
    int lights; // maximum active point lights, in submission order
    int ui_scale; // initial client size as a percentage of the logical canvas
    ShadowMode shadows;
} RenderProfile;

RenderProfile render_profile(const char *scale,const char *lights,const char *shadows,const char *ui);
RenderProfile render_environment(void);

typedef struct {
    uint32_t *pixels;
    RenderProfile profile;
    int submitted;
    int xedge[R3_WIDTH+1],yedge[R3_HEIGHT+1];
    double focal_x;
    int stride;
    double depth[R3_HEIGHT][R3_WIDTH]; // reciprocal view-space Z
    int width,height;
    int lamps,shadowLamps;
    PointLight3 lamp[R3_LIGHTS];
    bool casting,shadows;
    Shadow3 map;
    double x,y,z,cy,sy,cp,sp,focal;
    // Optional opaque triangle sink. NULL vertices transfer depth back to the CPU.
    bool (*solid)(const double *xyz,uint32_t rgb,double sun);
    bool draw_failed;
} Raster3D;

bool raster_visible(const Raster3D *r,const int lo[3],const int hi[3]);
void raster_end(Raster3D *r);
bool raster_begin_profile(Raster3D *r,FrameSource source,const int *camera,RenderProfile profile);
bool raster_begin(Raster3D *r,FrameSource source,const int *camera);
bool raster_light(Raster3D *r,const int *args);
bool raster_shadow_begin(Raster3D *r,const int *args);
bool raster_shadow_end(Raster3D *r);
bool raster_face(Raster3D *r,const int *xyz,int vertices);
// Vertices are (x,y,z,u,v), followed by one tint. UV scale: 1000 per repeat.
typedef struct {
    const unsigned char *rgba;
    int width,height;
} RasterTexture;
bool raster_uv(Raster3D *r,const int *vertices,int count,const RasterTexture *texture);
enum { R3_BATCH=16 };
void raster3_executor(RasterRound round);
// Packed triangle records padded to 16 integers. Null texture selects XYZ.
bool raster_batch3(Raster3D *r,const int *records,int count,const RasterTexture *tex);
#endif
