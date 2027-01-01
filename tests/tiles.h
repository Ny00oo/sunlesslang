// Exercise the real VM pool with a padded, non-tile-aligned borrowed surface.
#include "raster2d.h"
#include "cpu.h"
#include "background.h"
#include "watchdog.h"
#include <stdio.h>
enum { TWIDTH=813, THEIGHT=607, PITCH=827, AREA=PITCH*THEIGHT };
static uint32_t reference[AREA],output_pixels[AREA];
static unsigned char rgba[4*768*512],coverage[511*133],map_ids[29*21];
static _Thread_local bool tile_owner;
static SyncAtomic other_tiles;
static int acquisitions;
static unsigned rounds;

static bool tile_surface(void *ctx,FrameSurface *out){
    assert(tile_owner);
    acquisitions++;
    *out=(FrameSurface){ctx,TWIDTH,THEIGHT,PITCH};
    return true;
}
static bool tile_mask(const char *text,int w,int h,TextMask *mask){
    assert(tile_owner&&text&&w>=503&&h>=133);
    *mask=(TextMask){coverage,503,133,511};
    return true;
}
typedef struct { RasterWork work; void *data; } Probe;
static void probe_tile(void *ctx,unsigned i){
    Probe *p=ctx;
    if(!tile_owner) sync_add(&other_tiles,1);
    p->work(p->data,i);
}
static void probe_round(RasterWork work,void *ctx,unsigned count){
    assert(tile_owner&&count>0&&count<=128);
    Probe p={work,ctx};
    rounds++;
    vm_tiles(probe_tile,&p,count);
}

static void tile_scene(uint32_t *pixels){
    memset(pixels,0xa5,sizeof reference);
    Raster2D d={TWIDTH,THEIGHT,13,-21,{pixels,tile_surface}};
    RasterImage img={768,512,rgba,sizeof rgba};
    acquisitions=0;
    assert(raster_hud_rect(d,0,0,TWIDTH,THEIGHT,0x35281d));
    assert(raster_rect(d,-11,32,716,436,0xbabeef));
    assert(raster_circle(d,209,272,312,0x814990));
    assert(raster_region(d,-9,-41,768,512,0,0,768,512,img));
    assert(raster_line(d,0,0,813,575,0xabcdef));
    assert(raster_region(d,58,87,766,490,11,8,383,245,img));
    assert(raster_tilemap(d,-4,-27,29,21,64,32,33,35,img,map_ids,sizeof map_ids));
    assert(raster_label(d,56,123,0xd78ada,"tiles",tile_mask));
    assert(raster_region(d,31,-55,831,650,2,1,719,503,img));
    assert(acquisitions==9);
    for(int y=0;y<THEIGHT;y++) for(int x=TWIDTH;x<PITCH;x++)
        assert(pixels[y*PITCH+x]==UINT32_C(0xa5a5a5a5));
    map_ids[0]=255;
    assert(!raster_tilemap(d,13,-21,29,21,64,32,33,35,img,map_ids,sizeof map_ids));
    map_ids[0]=0;
    assert(acquisitions==9);
}
static bool tile_background(Background *w){return !sync_load(&w->cancel);}

static int tiles_test(bool measure){
    tile_owner=true;
    for(size_t i=0;i<sizeof rgba;i++) rgba[i]=(unsigned char)(i*19+i/7+i/121);
    for(size_t i=0;i<sizeof coverage;i++) coverage[i]=(unsigned char)(i*31);
    for(size_t i=0;i<sizeof map_ids;i++) map_ids[i]=(unsigned char)(i%192);
    raster_executor(NULL);
    raster_simd(false);
    tile_scene(reference);
    uint32_t hash=2166136261u;
    for(size_t i=0;i<AREA;i++) hash=(hash^reference[i])*16777619u;
    printf("2D reference %08x\n",(unsigned)hash);
    assert(hash==UINT32_C(0x35990d15)); // M19.8 scalar output, including padding
    if(measure){
        raster_simd(true);
        for(int round=0;round<3;round++) for(int k=0;k<3;k++){
            unsigned n=1u<<((round+k)%3);
            cpu_configure(cpu_plan((CpuTopology){4,4},n));
            raster_executor(n==1?NULL:vm_tiles);
            for(int i=0;i<5;i++) tile_scene(output_pixels);
            uint64_t start,end;
            assert(watch_now_ms(&start));
            for(int i=0;i<80;i++) tile_scene(output_pixels);
            assert(watch_now_ms(&end));
            assert(!memcmp(reference,output_pixels,sizeof reference));
            printf("threads=%u scenes=80 elapsed=%llu ms\n",n,(unsigned long long)(end-start));
            parallel_close();
        }
        raster_executor(NULL);
        return 0;
    }
    for(unsigned n=1;n<=4;n*=2){
        cpu_configure(cpu_plan((CpuTopology){4,4},n));
        raster_executor(probe_round);
        sync_store(&other_tiles,0);
        rounds=0;
        for(int pass=0;pass<6;pass++){
            Background w={.prepare=tile_background};
            assert(background_start(&w));
            raster_simd(pass%2!=0);
            tile_scene(output_pixels);
            assert(!memcmp(reference,output_pixels,sizeof reference));
            background_finish(&w,false);
            assert(sync_load(&w.state)==BG_READY);
        }
        parallel_close();
        unsigned worker_tiles=sync_load(&other_tiles);
        printf("threads=%u waves=%u worker_tiles=%u pixel parity OK\n",n,rounds,worker_tiles);
        assert(rounds>0&&(n==1?worker_tiles==0:worker_tiles>0));
    }
    raster_executor(NULL);
    return 0;
}
