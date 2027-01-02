// Included in the VM slice test executable, after loading a verified module.
// Exercise the same resource table and rasterizer without opening a window.
#include "watchdog.h"
#include <stdio.h>
#include <time.h>

static Value geometry_bytes(const int *words,int count){
    Value v={0};
    int type=FirstUser;
    while(type<ntypes&&!data[type].binary) type++;
    assert(type<ntypes);
    unsigned char *p=resize_file_bytes(&v,(Type)type,4u*count);
    assert(p);
    for(int i=0;i<count;i++) for(int j=0;j<4;j++) *p++=(unsigned char)((uint32_t)words[i]>>(8*j));
    return v;
}

static int indexed(int vertices,int faces,const int *words,int count){
    Value p[]={{.i=vertices},{.i=faces},geometry_bytes(words,count)};
    int handle=resource_call(API_console_resources_IndexedMesh,p);
    drop(p[2]);
    return handle;
}

static bool geometry_surface(void *ctx,FrameSurface *out){
    *out=(FrameSurface){ctx,96,64,96};
    return true;
}

static Value geometry_text(const char *s){
    Value v={0};
    size_t n=strlen(s)+1;
    Object *obj=calloc(1,sizeof(Object)+n);
    assert(obj);
    obj->bytes=sizeof(Object)+n;
    obj->refs=1;
    memcpy(obj+1,s,n);
    v.type=Text;
    v.obj=obj;
    return v;
}

static int geometry_test(void){
    static Raster3D r;
    uint32_t pixels[96*64]={0},reference[96*64];
    FrameSource src={pixels,geometry_surface};
    int camera[]={96,64,90,0,0,0,0,0};
    int square[]={-40,-40,100, -40,40,100, 40,40,100, 40,-40,100,
                  0,1,2,0xff8844, 0,2,3,0x4466ff};
    int uv[]={-40,-40,100,0,0, -40,40,100,0,1000, 40,40,100,1000,1000,
              40,-40,100,1000,0, 0,1,2,0xffffff, 0,2,3,0xffffff};
    int texels[]={-1,-16776961,-16711936,-65536};
    int plain=indexed(4,2,square,20),painted=indexed(4,2,uv,28);
    assert(plain>0&&painted>0&&plain!=painted&&indexed(4,2,square,20)==plain);
    assert(!indexed(4,2,square,19)&&!indexed(0,2,square,20));
    square[18]=-1;
    assert(!indexed(4,2,square,20));
    square[18]=4;
    assert(!indexed(4,2,square,20));
    square[18]=3;
    assert(resource_call(API_console_resources_UsedBytes,NULL)==192);
    Value texture[]={{.i=2},{.i=2},geometry_bytes(texels,4)};
    int tex=resource_call(API_console_resources_Texture,texture);
    assert(tex>0);
    Value sprite[]={geometry_text("uv.sls"),geometry_text(
        "SLS1 2 2;clear #ffffffff;pixel 1 0 #ff0000ff;pixel 0 1 #00ff00ff;pixel 1 1 #0000ffff")};
    assert(resource_call(API_console_resources_DefineSprite,sprite));
    assert(resource_call(API_console_resources_OpenSprite,sprite)==tex);
    assert(resource_call(API_console_resources_UsedBytes,NULL)==208);
    RasterTexture img={(unsigned char *)(texture[2].obj+1),2,2};
    drop(texture[2]);
    Value commands[15]={{.i=plain},{0},{.i=-50},{0},{0},
                        {.i=painted},{.i=tex},{.i=50},{0},{0},
                        {.i=plain},{0},{.i=500},{0},{0}};
    assert(!resource_draw(&r,commands,1));
    int actor=resource_call(API_console_resources_Composite,texture);
    assert(actor>0);
    Value part[11]={{.i=actor},{0},{0},{0},{0},{.i=2},{.i=2},{0},{0},{0},sprite[0]};
    assert(resource_call(API_console_resources_SetPart,part));
    const char *scales[]={"25","50","75","100"};
    for(int scale=0;scale<4;scale++){
        RenderProfile profile=render_profile(scales[scale],NULL,NULL,NULL);
        memset(pixels,0,sizeof pixels);
        assert(raster_begin_profile(&r,src,camera,profile));
        for(int t=0;t<2;t++) for(int f=0;f<2;f++){
            int stride=t?5:3,a[16];
            const int *base=t?uv:square,*face=base+4*stride+4*f;
            for(int j=0;j<3;j++){
                memcpy(a+j*stride,base+face[j]*stride,sizeof(int)*stride);
                a[j*stride]+=t?50:-50;
            }
            a[3*stride]=face[3];
            assert(t?raster_uv(&r,a,3,&img):raster_face(&r,a,3));
        }
        assert(pixels[32*96+32]&&pixels[32*96+64]);
        memcpy(reference,pixels,sizeof pixels);
        memset(pixels,0,sizeof pixels);
        assert(raster_begin_profile(&r,src,camera,profile));
        assert(resource_draw(&r,commands,3));
        assert(!memcmp(reference,pixels,sizeof pixels));
        memset(pixels,0,sizeof pixels);
        assert(raster_begin_profile(&r,src,camera,profile));
        commands[6].i=actor;
        assert(resource_draw(&r,commands,3));
        assert(!memcmp(reference,pixels,sizeof pixels));
        commands[6].i=tex;
    }
    Value release_actor={.i=actor};
    assert(resource_call(API_console_resources_Release,&release_actor));
    assert(!resource_draw(&r,commands,0)&&!resource_draw(&r,commands,1025));
    assert(raster_begin_profile(&r,src,camera,render_profile(NULL,NULL,NULL,NULL)));
    memset(pixels,0,sizeof pixels);
    commands[12].i=INT32_MAX;
    assert(!resource_draw(&r,commands,3));
    commands[12].i=500;
    commands[11].i=tex;
    assert(!resource_draw(&r,commands,3));
    commands[11].i=0;
    for(int i=0;i<96*64;i++) assert(!pixels[i]);
    // Budget includes the off-screen instance. Reserve before the first write.
    assert(watch_start(0,5,0)&&!watch_native());
    assert(!resource_draw(&r,commands,3)&&watch_poll());
    for(int i=0;i<96*64;i++) assert(!pixels[i]);
    assert(watch_start(0,6,0)&&!watch_native()&&resource_draw(&r,commands,3));
    assert(watch_native());
    watch_end();
    for(int k=0;k<2;k++) for(int side=-1;side<=1;side+=2){
        int point[]={0,0,100};
        point[k]=side*200;
        assert(!raster_visible(&r,point,point));
    }
    assert(!raster_visible(&r,(int[]){-1,-1,-50},(int[]){1,1,9}));
    assert(raster_visible(&r,(int[]){-1,-1,0},(int[]){1,1,10}));
    assert(raster_visible(&r,(int[]){150,0,100},(int[]){200,0,100}));
    assert(raster_visible(&r,(int[]){-600,-600,80},(int[]){600,600,90}));
    camera[6]=900;
    assert(raster_begin(&r,src,camera));
    assert(raster_visible(&r,(int[]){100,0,0},(int[]){100,0,0}));
    assert(!raster_visible(&r,(int[]){0,0,100},(int[]){0,0,100}));
    camera[6]=0;
    assert(raster_begin(&r,src,camera));
    assert(raster_shadow_begin(&r,(int[]){500,100,300,0,1000}));
    assert(resource_draw(&r,commands+10,1)&&r.map.height[384][384]>-100);
    assert(raster_shadow_end(&r));
    // A full batch fits, but the accumulated triangle limit is independent.
    static Value group[1024*5];
    for(int i=0;i<1024;i++){
        group[i*5].i=plain;
        group[i*5+2].i=500;
    }
    assert(resource_draw(&r,group,1024));
    int larger[12+65*4];
    memcpy(larger,square,12*sizeof(int));
    for(int i=0;i<65;i++) memcpy(larger+12+4*i,square+12,4*sizeof(int));
    int mesh65=indexed(4,65,larger,12+4*65);
    assert(mesh65);
    for(int i=0;i<1024;i++) group[i*5].i=mesh65;
    assert(!resource_draw(&r,group,1024));
    // Optional timing compares identical fully offscreen triangle streams.
    if(getenv("SUNLESS_GEOMETRY_BENCH")){
        enum { FACES=4096, RUNS=200 };
        int *many=calloc(12+4*FACES,sizeof *many);
        assert(many);
        memcpy(many,square,12*sizeof *many);
        for(int i=0;i<FACES;i++) memcpy(many+12+4*i,square+12,4*sizeof *many);
        int big=indexed(4,FACES,many,12+4*FACES);
        free(many);
        assert(big>0);
        commands[10].i=big;
        int outside[]={460,-40,100,460,40,100,540,40,100,0xff8844};
        clock_t start=clock();
        for(int i=0;i<RUNS*FACES;i++) assert(raster_face(&r,outside,3));
        clock_t middle=clock();
        // Repeat the much shorter culled path separately for clock resolution.
        for(int i=0;i<RUNS*10000;i++) assert(resource_draw(&r,commands+10,1));
        printf("outside triangles=%d direct_ticks=%ld culled_ticks_x10000=%ld hz=%ld\n",
               RUNS*FACES,(long)(middle-start),(long)(clock()-middle),(long)CLOCKS_PER_SEC);
    }
    resource_clear();
    assert(!resource_draw(&r,commands,1));
    assert(!resource_call(API_console_resources_OpenSprite,sprite));
    assert(!resource_call(API_console_resources_UsedBytes,NULL));
    assert(resource_call(API_console_resources_DefineSprite,sprite));
    int fresh=resource_call(API_console_resources_OpenSprite,sprite);
    assert(fresh>0 && fresh!=tex);
    resource_clear();
    free(sprite[0].obj);
    free(sprite[1].obj);
    puts("Geometry OK");
    return 0;
}
