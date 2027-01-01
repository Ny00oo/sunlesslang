// One process per trial. Keep validation, allocation and output outside timed regions.
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "vm.h"
#include "winhost.h"
#include "raster2d.h"
#include "raster3d.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
static long long hz;
static long long ticks(void){
    LARGE_INTEGER t;
    if(!QueryPerformanceCounter(&t)) exit(2);
    return t.QuadPart;
}
static long long peak(void){
    PROCESS_MEMORY_COUNTERS p;
    if(!GetProcessMemoryInfo(GetCurrentProcess(),&p,sizeof p)) exit(2);
    return p.PeakWorkingSetSize;
}
#else
#include <sys/resource.h>
#include <time.h>
static const long long hz=1000000000;
static long long ticks(void){
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)) exit(2);
    return t.tv_sec*1000000000LL+t.tv_nsec;
}
static long long peak(void){
    struct rusage p;
    if(getrusage(RUSAGE_SELF,&p)) exit(2);
    return p.ru_maxrss*1024LL;
}
#endif

enum { W=600,H=400,N=120 };
static uint32_t pixels[H*W];
static unsigned char tile[16*16*4];
static bool acquire(void *ctx,FrameSurface *out){
    (void)ctx;
    *out=(FrameSurface){pixels,W,H,W};
    return true;
}

static bool faces(Raster3D *r,int phase){
    for(int i=0;i<48;i++){
        int x=(i%8)*240-900+phase,y=(i/8)*140-400,z=1450+i*16;
        int quad[]={x,y,z, x,y+100,z, x+160,y+100,z, x+160,y,z, 0x78bced};
        if(!raster_face(r,quad,4)) return false;
    }
    return true;
}

static bool draw(Raster3D *r,bool lit,int phase){
    FrameSource src={NULL,acquire};
    Raster2D dst={W,H,0,0,src};
    if(!raster_rect(dst,0,0,W,H,0x203050)) return false;
    if(!r){
        RasterImage img={16,16,tile,sizeof tile};
        for(int i=0;i<96;i++){
            int x=(47*i+phase)%W,y=(79*i+phase)%H;
            if(!raster_circle(dst,x,y,12,0xeab562) ||
               !raster_line(dst,x,y,x+42,y+32,0xffffff) ||
               !raster_region(dst,x,y,32,32,0,0,16,16,img)) return false;
        }
        return true;
    }
    if(!raster_begin(r,src,(int[]){W,H,70,0,0,0,0,0})) return false;
    if(lit && (!raster_light(r,(int[]){-600,300,900,2400,0xff8844,100}) ||
               !raster_light(r,(int[]){600,400,1100,2400,0x6699ff,100}) ||
               !raster_shadow_begin(r,(int[]){0,1500,4000,480,450}) ||
               !faces(r,phase) || !raster_shadow_end(r))) return false;
    RasterTexture tex={tile,16,16};
    int floor_quad[]={-2000,-420,500,0,0, -2000,-420,4000,0,8000,
                       2000,-420,4000,8000,8000, 2000,-420,500,8000,0,0xffffff};
    if(!faces(r,phase)||!raster_uv(r,floor_quad,4,&tex)) return false;
    raster_end(r);
    return true;
}

#ifdef SUNLESS_THREAD_BENCH
#include "thread_run.h"
#else
#ifdef _WIN32
int sunless_main(int argc,char **argv){
    LARGE_INTEGER f;
    if(!QueryPerformanceFrequency(&f)) return 2;
    hz=f.QuadPart;
#else
int main(int argc,char **argv){
#endif
    if(argc!=4 || !read_module(argv[1]) || !verify()) return 3;
    bool flat=!strcmp(argv[2],"2d"),lit=!strcmp(argv[2],"lit");
    bool quick=!strcmp(argv[3],"smoke");
    if((!flat&&!lit&&strcmp(argv[2],"3d"))||(!quick&&strcmp(argv[3],"full"))) return 4;
    Raster3D *r=flat?NULL:calloc(1,sizeof *r);
    if(!flat&&!r) return 5;
    for(int i=0;i<256;i++){
        tile[4*i]=i;
        tile[4*i+1]=180;
        tile[4*i+2]=240;
        tile[4*i+3]=i%2?255:128;
    }
    long long vm[N],native[N];
    unsigned hashes[N];
    int count=quick?6:N;
    for(int i=-(count/2);i<count;i++){
        int phase=(i+60)%60;
        long long start=ticks();
        if(execute_main()!=0) return 6;
        long long split=ticks();
        if(!draw(r,lit,phase)) return 7;
        long long stop=ticks();
        if(i<0) continue;
        vm[i]=split-start;
        native[i]=stop-split;
        unsigned hash=2166136261u;
        for(int j=0;j<W*H;j++) hash=(hash^pixels[j])*16777619u;
        hashes[i]=hash;
    }
    printf("%lld %lld\n",hz,peak());
    for(int i=0;i<count;i++) printf("%lld %lld %08x\n",vm[i],native[i],hashes[i]);
    free(r);
    return 0;
}
#endif
