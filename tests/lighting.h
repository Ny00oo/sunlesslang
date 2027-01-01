// Reuse the padded M19.10 surface and UV fixtures. Compare every active
// shadow texel, including cube face borders, before comparing the final image.
static Raster3D light_reference;
static void light_scene(Raster3D *r,uint32_t *pixels,RenderProfile profile){
    int args[]={257,171,71,0,0,0,0,0};
    memset(pixels,0x55,sizeof image3);
    assert(raster_begin_profile(r,(FrameSource){pixels,surface3},args,profile));
    for(int i=0;i<profile.lights;i++){
        int light[]={-90+i*25,58-i*11,70+i*12,290,0x886699+i*256,80};
        assert(raster_light(r,light));
    }
    int sun[]={0,145,470,455,-307};
    assert(raster_shadow_begin(r,sun));
    assert(r->shadowLamps==(profile.shadows==SHADOW_FULL?profile.lights:0));
    int roof[]={-65,80,95,-65,80,170,65,80,170,65,80,95,0xffffff};
    assert(raster_face(r,roof,4));
    assert(raster_batch3(r,faces3,8,&texture3));
    assert(raster_batch3(r,plain3,4,NULL));
    assert(raster_shadow_end(r));
    if(profile.lights<R3_LIGHTS){
        int late[]={0,15,12,270,0xffffff,20};
        assert(raster_light(r,late));
        assert(r->shadowLamps==(profile.shadows==SHADOW_FULL?profile.lights:0));
    }
    assert(raster_batch3(r,plain3,8,NULL));
    assert(raster_batch3(r,faces3,8,&texture3));
    int wall[]={-110,-85,275,-110,85,275,110,85,275,110,-85,275,0xcccccc};
    assert(raster_face(r,wall,4));
}

static int lighting_test(bool measure){
    tile_owner=true;
    inputs3();
    faces3[15]=0xffffff;
    faces3[47]=0x7fffffff;
    faces3[63]=(int)0x80ffffffu;
    // Captured with the scalar renderer from 668dca1.
    const uint32_t previous[]={
        0xd592f4e8,0x0850f07c,0x0850f07c,0x3d1b1470,0xe189341c,0xb67d5168,
        0xd5800090,0x61007a5c,0x4a610198,0xf3855a9e,0xda88123e,0xda88123e,
        0x8d3168c0,0x8682c3a6,0xf57d27e0,0xc0de0b22,0xd84f5e76,0x385071bc,
        0xe4213d80,0x90dffea7,0x90dffea7,0x486e73e1,0x4253bd2f,0xb0b00aed,
        0xf68e42fd,0x62e133c3,0xd809598c,0x30d0255a,0x07c0874f,0x07c0874f,
        0xa377978e,0x8f01551d,0x776d8084,0x734509b6,0x79e4bb24,0x4ebbeb0e,
    };
    const int limits[]={0,2,8};
    for(unsigned n=1;n<=4;n*=2){
        cpu_configure(cpu_plan((CpuTopology){4,4},n));
        if(measure){
            RenderProfile p={100,8,100,SHADOW_FULL};
            raster3_executor(n==1?NULL:vm_tiles);
            light_scene(&camera3,image3,p);
            uint64_t start,end;
            assert(watch_now_ms(&start));
            for(int i=0;i<20;i++) light_scene(&camera3,image3,p);
            assert(watch_now_ms(&end));
            printf("threads=%u scenes=20 ms=%llu\n",n,(unsigned long long)(end-start));
        }else{
            sync_store(&other_tiles,0);
            for(int scale=25;scale<=100;scale+=25)
            for(int l=0;l<3;l++)
            for(int m=0;m<3;m++){
                RenderProfile p={scale,limits[l],100,(ShadowMode)m};
                raster3_executor(NULL);
                light_scene(&light_reference,expected3,p);
                raster3_executor(probe_round);
                light_scene(&camera3,image3,p);
                assert(hash3()==previous[(scale/25-1)*9+l*3+m]);
                assert(!memcmp(expected3,image3,sizeof expected3));
                assert(!memcmp(light_reference.depth,camera3.depth,sizeof camera3.depth));
                if(m!=SHADOW_OFF) assert(!memcmp(light_reference.map.height,camera3.map.height,sizeof camera3.map.height));
                for(int i=0;i<camera3.shadowLamps;i++)
                    assert(!memcmp(light_reference.lamp[i].cube,camera3.lamp[i].cube,sizeof camera3.lamp[i].cube));
            }
            printf("threads=%u worker_tasks=%u profiles=36 maps, color and depth OK\n",n,sync_load(&other_tiles));
            assert((n==1)==(sync_load(&other_tiles)==0));
        }
        parallel_close();
    }
    raster3_executor(NULL);
    return 0;
}
