// Offscreen regression with a non-integral scale, row padding, alpha cutouts,
// equal-depth faces, repeated negative UVs and a near-plane crossing.
enum { W3=599,H3=397,P3=613 };
static Raster3D camera3;
static uint32_t image3[P3*H3],expected3[P3*H3];
static double depth3[R3_HEIGHT][R3_WIDTH];
static const unsigned char atlas3[]={
    255,10,20,0, 100,220,50,128, 40,90,255,255,
    90,255,60,220, 30,128,190,0, 230,130,220,90
};
static const RasterTexture texture3={atlas3,3,2};
static int faces3[16*R3_BATCH],plain3[16*R3_BATCH];
static bool surface3(void *ctx,FrameSurface *out){
    *out=(FrameSurface){ctx,W3,H3,P3};
    return true;
}
static void inputs3(void){
    for(int i=0;i<R3_BATCH;i++){
        int x=(i%4)*58-92,y=(i/4)*34-55,z=190-6*i;
        int uv[]={x-52,y-50,z,-300,1300, x,y+60,z+20,500,-400,
                  x+59,y-50,z-12,1700,1200,0x71ffddbb};
        memcpy(faces3+16*i,uv,sizeof uv);
        int xyz[]={x-69,y-54,z+80, x,y+50,z+80, x+66,y-54,z+80,0x62123456+i*1024};
        memcpy(plain3+16*i,xyz,sizeof xyz);
    }
    faces3[2]=6;
    memcpy(faces3+16,faces3,16*sizeof(int));
    faces3[31]=0xff00ff;
    memset(plain3+32,0,16*sizeof(int));
}

static void scene3(int scale){
    Raster3D *r=&camera3;
    int args[]={W3,H3,71,0,0,0,0,0};
    RenderProfile profile={scale,1,100,SHADOW_OFF};
    for(int i=0;i<P3*H3;i++) image3[i]=(i*719u)&0xffffff;
    assert(raster_begin_profile(r,(FrameSource){image3,surface3},args,profile));
    int light[]={30,40,12,270,0x8080ff,60};
    assert(raster_light(r,light));
    assert(raster_batch3(r,plain3,R3_BATCH,NULL));
    assert(raster_batch3(r,faces3,R3_BATCH,&texture3));
    int overlay[]={-93,-43,82,-500,1100, 0,58,98,700,-30, 96,-55,114,2000,980,0xffffff};
    assert(raster_uv(r,overlay,3,&texture3));
    // A later solid must be visible through transparent texels.
    int quad[]={-250,-150,305,-250,150,305,250,150,305,250,-150,305,0x4477bb};
    assert(raster_face(r,quad,4));
    for(int y=0;y<H3;y++) for(int x=W3;x<P3;x++)
        assert(image3[y*P3+x]==((unsigned)(y*P3+x)*719u&0xffffff));
}
static uint32_t hash3(void){
    uint32_t h=2166136261u;
    for(int i=0;i<P3*H3;i++) h=(h^image3[i])*16777619u;
    return h;
}

static int tiles3_test(bool measure){
    tile_owner=true;
    inputs3();
    // M19.9 scalar renderer, including padding.
    const uint32_t previous[]={0x8db8eaec,0xf4058098,0xc39785db,0xcd4f05ac};
    const int scales[]={100,75,50,25};
    for(unsigned s=0;s<(measure?1u:4u);s++){
        raster3_executor(NULL);
        scene3(scales[s]);
        printf("scale=%d hash=%08x\n",scales[s],(unsigned)hash3());
        assert(hash3()==previous[s]);
        memcpy(expected3,image3,sizeof expected3);
        memcpy(depth3,camera3.depth,sizeof depth3);
        for(unsigned n=1;n<=4;n*=2){
            cpu_configure(cpu_plan((CpuTopology){4,4},n));
            sync_store(&other_tiles,0);
            rounds=0;
            raster3_executor(measure?(n==1?NULL:vm_tiles):probe_round);
            scene3(scales[s]);
            uint64_t start,end;
            assert(watch_now_ms(&start));
            int repeats=measure?24:1;
            for(int i=0;i<repeats;i++) scene3(scales[s]);
            assert(watch_now_ms(&end));
            assert(!memcmp(expected3,image3,sizeof expected3));
            assert(!memcmp(depth3,camera3.depth,sizeof depth3));
            parallel_close();
            if(measure) printf("threads=%u scenes=%d elapsed=%llu ms\n",n,repeats,(unsigned long long)(end-start));
            else{
                printf("threads=%u waves=%u worker_tasks=%u color and depth OK\n",n,rounds,sync_load(&other_tiles));
                assert(rounds>0);
                if(n>1&&s==0) assert(sync_load(&other_tiles)>0);
            }
        }
    }
    raster3_executor(NULL);
    return 0;
}
