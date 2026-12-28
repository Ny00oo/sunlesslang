// Deterministic offscreen scene. No window, clock, files or system fonts.
#include "raster2d.h"
#include "raster3d.h"
#include "watchdog.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

const char *watch_poll(void){return NULL;}
enum { W=600,H=400 };
static uint32_t pixels[H*W];
static Raster3D r;
static bool acquire(void *ctx,FrameSurface *out){
    (void)ctx;
    *out=(FrameSurface){pixels,W,H,W};
    return true;
}

static bool boxes(void){
    for(int i=0;i<5;i++){
        int x=-780+i*310,z=1260+i*135,y=90+(i%3)*130;
        int front[]={x,-290,z,x,y,z,x+215,y,z,x+215,-290,z,0xe68c47};
        int side[]={x+215,-290,z,x+215,y,z,x+215,y,z+210,x+215,-290,z+210,0x45949d};
        int back[]={x,-290,z+210,x,y,z+210,x,y,z,x,-290,z,0x79becb};
        if(!raster_face(&r,front,4)||!raster_face(&r,side,4)||!raster_face(&r,back,4)) return false;
    }
    return true;
}

static bool scene(RenderProfile profile){
    FrameSource src={NULL,acquire};
    Raster2D dst={W,H,0,0,src};
    unsigned char tile[16*16*4];
    for(int i=0;i<256;i++){
        int c=((i/4)^(i/64))&1;
        tile[4*i]=c?58:104;tile[4*i+1]=c?101:153;
        tile[4*i+2]=c?125:164;tile[4*i+3]=255;
    }
    RasterTexture tex={tile,16,16};
    int floor_quad[]={-3000,-290,350,0,0,-3000,-290,3500,0,4000,
                      3000,-290,3500,8000,4000,3000,-290,350,8000,0,0xffffff};
    if(!raster_rect(dst,0,0,W,H,0x13263e)||!raster_circle(dst,455,90,44,0xffcb70)||
       !raster_begin_profile(&r,src,(int[]){W,H,70,0,0,0,0,0},profile)||
       !raster_light(&r,(int[]){-420,480,1000,1900,0xffbb66,160})||
       !raster_light(&r,(int[]){630,250,1240,1600,0x55ccff,150})||
       !raster_shadow_begin(&r,(int[]){0,1450,3600,650,450})||
       !boxes()||!raster_shadow_end(&r)||!boxes()||
       !raster_uv(&r,floor_quad,4,&tex)) return false;
    raster_end(&r);
    // Fixed HUD and clipped alpha ramps exercise both vector and scalar tails.
    if(!raster_hud_rect(dst,17,17,161,19,0x091220)||
       !raster_hud_rect(dst,20,20,119,13,0x66e0c3)||
       !raster_line(dst,295,200,305,200,0xffffff)||
       !raster_line(dst,300,195,300,205,0xffffff)) return false;
    for(int i=0;i<256;i++) tile[4*i+3]=(unsigned char)i;
    RasterImage img={16,16,tile,sizeof tile};
    return raster_region(dst,-3,360,32,32,0,0,16,16,img)&&
           raster_region(dst,35,371,16,16,0,0,16,16,img)&&
           raster_region(dst,568,358,37,43,0,0,16,16,img);
}

int main(int argc,char **argv){
    if(argc!=5) return 2;
#ifdef _WIN32
    if(_setmode(_fileno(stdout),_O_BINARY)<0) return 3;
#endif
    raster_simd(!strcmp(argv[4],"auto"));
    if(!scene(render_profile(argv[1],argv[2],argv[3],NULL))) return 4;
    for(int y=0;y<H;y++){
        unsigned char row[3*W];
        for(int x=0;x<W;x++) for(int k=0;k<3;k++)
            row[3*x+k]=(unsigned char)(pixels[y*W+x]>>(16-8*k));
        if(fwrite(row,1,sizeof row,stdout)!=sizeof row) return 5;
    }
    return 0;
}
