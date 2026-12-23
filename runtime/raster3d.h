#ifndef SUNLESS_RASTER3D_H
#define SUNLESS_RASTER3D_H
#include <stdint.h>
#include <stdbool.h>

// Top-down RGB target. The caller owns the pixels for the duration of a pass.
enum { R3_WIDTH=600, R3_HEIGHT=400 };
typedef struct {
    uint32_t *pixels;
    double depth[R3_HEIGHT][R3_WIDTH]; // reciprocal view-space Z
    int width,height;
    double x,y,z,cy,sy,cp,sp,focal;
} Raster3D;

bool raster_begin(Raster3D *r,uint32_t *pixels,const int *camera);
bool raster_face(Raster3D *r,const int *xyz,int vertices);
// Vertices are (x,y,z,u,v), followed by one tint. UV scale: 1000 per repeat.
typedef struct {
    const unsigned char *rgba;
    int width,height;
} RasterTexture;
bool raster_uv(Raster3D *r,const int *vertices,int count,const RasterTexture *texture);
#endif
