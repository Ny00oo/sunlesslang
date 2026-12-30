#ifndef SUNLESS_WINHOST_H
#define SUNLESS_WINHOST_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "window.h"
void win_renderer(bool automatic);
bool win_renderer_failed(void);
WindowState *win_input_window(void);
#include "raster2d.h"
#include "raster3d.h"
Raster3D *win_mesh_target(void);
int sunless_main(int argc,char **argv);
FILE *win_module(const char *path,const char *mode);
bool win_sha256(unsigned char *bytes,size_t n,unsigned char *digest);
int win_ray(const char *op,const int *args,const char *art);
bool win_draw3d(const int *args,int count);
bool win_toggle_fullscreen(void);
int win_frame(void);
bool win_down(int key);
bool win_mouse_capture(bool enabled);
int win_delta_x(void);
int win_delta_y(void);
int win_mouse_x(void);
int win_mouse_y(void);
bool win_button(int button);
bool win_tone(int hz,int ms);
bool win_load(int slot,const unsigned char *p,size_t size);
bool win_loop(int slot);
bool win_stop_music(void);
bool win_volume(bool background,int percent);
bool win_play(int slot,int volume);
bool win_stop(int slot,bool unload);
void win_audio_suspend(bool paused);
void win_audio_close(void);
typedef RasterImage WinImage;
bool win_uv(const int *args,int vertices,WinImage img);
bool win_circle(int cx,int cy,int radius,int rgb);
bool win_line(int x1,int y1,int x2,int y2,int rgb);
bool win_camera(int x,int y);
bool win_hud_rect(int x,int y,int w,int h,int rgb);
bool win_region(int x,int y,int w,int h,int sx,int sy,int sw,int sh,WinImage img);
bool win_tilemap(int x,int y,int cols,int rows,int tw,int th,int dw,int dh,
                 WinImage img,const unsigned char *ids,size_t size);
bool win_rect(int x,int y,int w,int h,int rgb);
bool win_sprite(int x,int y,int w,int h,uint64_t width,uint64_t height,
                const unsigned char *pixels,size_t length);
bool win_glyph(int x,int y,int rgb,int cp);
bool win_label(int x,int y,int rgb,const char *message);
#ifdef SUNLESS_ENGINE_TEST
bool win_audio_test(void);
uint32_t win_pixel(int x,int y);
#endif
bool win_ai_guide(void);
bool win_console(const char *s,size_t n);
void win_close(void *fd);
int win_list(const char *path,int (*accept)(void *,const char *),void *context);
int win_open(const char *path,void **out);
int win_info(void *fd,uint64_t *size,int64_t *sec,int64_t *nsec);
int win_read(void *fd,unsigned char *buf,size_t n,bool range,uint64_t offset);
int win_score(const unsigned char *data,size_t size);
int win_write(const char *path,const unsigned char *data,size_t size);
#endif
