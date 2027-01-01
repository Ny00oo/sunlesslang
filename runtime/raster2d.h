#ifndef SUNLESS_RASTER2D_H
#define SUNLESS_RASTER2D_H
#include "frame.h"
#include <stddef.h>

typedef struct {
    uint64_t width,height;
    const unsigned char *data;
    size_t length;
} RasterImage;

// Opaque XRGB8888 destination. Source RGBA and tile IDs must remain
// immutable and separate from the borrowed output for the whole call.
typedef struct {
    int width,height,cam_x,cam_y;
    FrameSource output;
} Raster2D;

// Set only by the owner between calls. A round joins all lanes before return.
// Index zero belongs to the owner. Callbacks do not access host or VM state.
typedef void (*RasterWork)(void *ctx,unsigned index);
typedef void (*RasterRound)(RasterWork work,void *ctx,unsigned count);
void raster_executor(RasterRound round);
#include "profiler.h"
void vm_tiles_kind(RasterWork work,void *ctx,unsigned count,PfKind kind);
void vm_tiles(RasterWork work,void *ctx,unsigned count);

// HUD coordinates are strict screen bounds. World rectangles are clipped.
bool raster_hud_rect(Raster2D dst,int x,int y,int w,int h,int rgb);
bool raster_rect(Raster2D dst,int x,int y,int w,int h,int rgb);
bool raster_circle(Raster2D dst,int cx,int cy,int radius,int rgb);
bool raster_line(Raster2D dst,int x1,int y1,int x2,int y2,int rgb);

// A synchronous provider returns a borrowed top-down 8-bit coverage mask.
// The mask starts at the HUD origin and remains valid until the next call.
typedef struct {
    const unsigned char *data;
    int width,height,stride;
} TextMask;
typedef bool (*TextProvider)(const char *utf8,int width,int height,TextMask *out);
bool raster_label(Raster2D dst,int x,int y,int rgb,const char *text,TextProvider render);

// Single render thread. False means this build uses the scalar fallback.
bool raster_simd(bool enabled);
bool raster_image_valid(RasterImage img);
bool raster_region(Raster2D dst,int x,int y,int w,int h,int sx,int sy,int sw,int sh,RasterImage img);
bool raster_tilemap(Raster2D dst,int x,int y,int cols,int rows,int tw,int th,int dw,int dh,
                    RasterImage img,const unsigned char *ids,size_t size);
#endif
