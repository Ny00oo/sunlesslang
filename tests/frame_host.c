#include "../runtime/watchdog.h"

// Deterministic expiry between two scanline groups without sleeping.
static int remaining_polls=-1;
const char *watch_poll(void){
    if(remaining_polls<0) return 0;
    if(!remaining_polls) return "SL-R007";
    remaining_polls--;
    return 0;
}

#include "frame.h"
#include "window.h"
#include "raster3d.h"
#include "raster2d.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    int64_t time;
    int waits,pumps,shown;
    bool closed,fail_clock,fail_wait,fail_show;
} Fake;
static uint32_t pixels[]={1,2,0,3,4,0};
static bool clock_read(void *ctx,int64_t *value){
    Fake *f=ctx;
    *value=f->time;
    return !f->fail_clock;
}
static bool wait_ticks(void *ctx,int64_t ticks,int64_t hz){
    Fake *f=ctx;
    assert(hz==60000&&ticks>0);
    f->waits++;
    f->time+=f->waits==1?ticks/2:ticks;
    return !f->fail_wait;
}
static bool pump(void *ctx){
    Fake *f=ctx;
    f->pumps++;
    return !f->closed;
}
static bool show(void *ctx,FrameView v){
    Fake *f=ctx;
    assert(f->pumps==f->shown+1);
    assert(v.pixels==pixels&&v.width==2&&v.height==2&&v.stride==3);
    assert(v.pixels[v.stride+1]==4);
    f->shown++;
    return !f->fail_show;
}
typedef struct {
    FrameSurface view;
    int requests;
    bool ready;
} MemorySurface;

static bool acquire(void *ctx,FrameSurface *out){
    MemorySurface *m=ctx;
    m->requests++;
    *out=m->view;
    return m->ready;
}

static void test_simd(void){
    enum { W=257, P=523 };
    unsigned char src[4*W+1];
    uint32_t reference[P],result[P];
    RasterImage img={W,1,src+1,4*W};
    MemorySurface m={{reference,517,1,P},0,true};
    Raster2D dst={517,1,0,0,{&m,acquire}};
    bool accelerated=raster_simd(true);
#ifdef SUNLESS_NO_SIMD
    assert(!accelerated);
#elif defined(__x86_64__) && defined(__SSE2__)
    assert(accelerated);
#endif
    for(int a=0;a<256;a++){
        for(int i=0;i<W;i++){
            unsigned char *p=src+1+4*i;
            p[0]=i;p[1]=255-i;p[2]=i*79;p[3]=a;
        }
        for(int scale=1;scale<=3;scale++) for(int x=-5;x<=7;x++){
            for(int i=0;i<P;i++) reference[i]=result[i]=0x932412feu+i*0x39274581u;
            m.view.pixels=reference;
            raster_simd(false);
            assert(raster_region(dst,x,0,W*scale,1,0,0,W,1,img));
            m.view.pixels=result;
            raster_simd(true);
            assert(raster_region(dst,x,0,W*scale,1,0,0,W,1,img));
            assert(!memcmp(reference,result,sizeof result));
        }
    }
    puts(accelerated?"SSE2: scalar parity OK":"Scalar fallback OK");
}

static void test_profiles(void){
    static Raster3D r;
    uint32_t data[9*13];
    MemorySurface m={{data,11,9,13},0,true};
    FrameSource source={&m,acquire};
    const int camera[]={11,9,90,0,0,0,0,0};
    const int face[]={-250,-250,100,-250,250,100,250,250,100,250,-250,100,0x808080};
    const int lamp[]={0,0,20,500,0xffffff,100};
    const int map[]={0,0,500,480,450};
    RenderProfile fallback=render_profile("-1","foo","SUN","900");
    assert(fallback.scale==100&&fallback.lights==8&&fallback.shadows==SHADOW_FULL&&fallback.ui_scale==100);
    const char *scales[]={"25","50","75","100"};
    const char *levels[]={"off","low","full"};
    const char *shadows[]={"off","sun","full"};
    for(int k=0;k<4;k++) for(int l=0;l<3;l++) for(int h=0;h<3;h++){
        RenderProfile profile=render_profile(scales[k],levels[l],shadows[h],"150");
        assert(profile.ui_scale==150);
        memset(data,0,sizeof data);
        assert(raster_begin_profile(&r,source,camera,profile));
        assert(r.width==(11*(k+1)+3)/4&&r.height==(9*(k+1)+3)/4);
        assert(!raster_light(&r,(int[]){0,0,0,0,0,0}));
        for(int i=0;i<8;i++) assert(raster_light(&r,lamp));
        assert(!raster_light(&r,lamp)&&r.lamps==(l==0?0:l==1?2:8));
        r.map.height[0][0]=42;
        r.lamp[0].cube[0][0][0]=42;
        assert(!raster_shadow_end(&r)&&raster_shadow_begin(&r,map));
        assert((r.map.height[0][0]==42)==(h==0));
        assert((r.lamp[0].cube[0][0][0]==42)==(h!=2||l==0));
        assert(!raster_shadow_begin(&r,map)&&r.shadowLamps==(h==2?r.lamps:0));
        assert(raster_face(&r,face,4)&&raster_shadow_end(&r));
        for(int i=0;i<9*13;i++) assert(!data[i]);
        assert(raster_face(&r,face,4));
        for(int y=0;y<9;y++) for(int x=0;x<13;x++)
            assert((data[y*13+x]!=0)==(x<11));
        Raster2D ui={11,9,0,0,source};
        uint32_t neighbor=data[1];
        assert(raster_hud_rect(ui,0,0,1,1,0x123456));
        assert(data[0]==0x123456&&data[1]==neighbor);
    }
    // A reduced sample may cover several differently colored UI pixels.
    assert(raster_begin_profile(&r,source,camera,render_profile("25","off","off",NULL)));
    int translucent[13];
    memcpy(translucent,face,sizeof face);
    translucent[12]=0x40808080;
    data[0]=0;data[1]=0xffffff;
    assert(raster_face(&r,translucent,4)&&data[0]!=data[1]&&data[0]&&data[1]!=0xffffff);
    fallback.scale=0;
    assert(!raster_begin_profile(&r,source,camera,fallback)&&!raster_face(&r,face,4));
    puts("Profiles: 36 combinations, odd stride, light limits, alpha and UI OK");
}

static void test_surface(void){
    static Raster3D r;
    RenderProfile defaults=render_profile(NULL,NULL,NULL,NULL);
    const int camera[]={8,8,90,0,200,0,0,-900};
    const int face[]={-180,0,-180,-180,0,0,0,0,0,0,0,-180,0x808080};
    uint32_t data[8*11]={0};
    for(int y=0;y<8;y++)
        for(int x=8;x<11;x++) data[y*11+x]=0xdeadbeef;
    MemorySurface m={{data,8,8,11},0,true};
    FrameSource source={&m,acquire};
    assert(raster_begin_profile(&r,source,camera,defaults));
    assert(raster_face(&r,face,4)&&m.requests==1);
    // Reference captured with the original 600-pixel DIB pitch.
    for(int y=0;y<8;y++){
        for(int x=0;x<11;x++){
            uint32_t expected=x>=8?0xdeadbeef:(y>=4&&x<4?0x747474:0);
            assert(data[y*11+x]==expected);
        }
    }
    assert(r.depth[4][0]>0);
    uint32_t second[64]={0};
    m.view=(FrameSurface){second,8,8,8};
    assert(raster_begin_profile(&r,source,camera,defaults)&&r.depth[4][0]==0);
    assert(raster_face(&r,face,4)&&second[32]==0x747474);
    raster_end(&r);
    assert(!raster_face(&r,face,4));
    assert(raster_begin_profile(&r,source,camera,defaults));
    m.ready=false;
    assert(!raster_begin_profile(&r,source,camera,defaults)&&!raster_face(&r,face,4));
    m.ready=true;
    m.view.stride=7;
    assert(!raster_begin_profile(&r,source,camera,defaults));
    m.view=(FrameSurface){second,8,7,8};
    assert(!raster_begin_profile(&r,source,camera,defaults));
    m.view=(FrameSurface){NULL,8,8,8};
    assert(!raster_begin_profile(&r,source,camera,defaults));
    puts("Surface: reference pixels, stride, depth reset and lifetime OK");
}

static void test_alpha_ramp(void){
    // A colored ramp checks all 256 opacities, including the two endpoints.
    unsigned char rgba[256*4];
    uint32_t data[256];
    MemorySurface m={{data,256,1,256},0,true};
    Raster2D dst={256,1,0,0,{&m,acquire}};
    for(int i=0;i<256;i++){
        rgba[4*i]=1;
        rgba[4*i+1]=255;
        rgba[4*i+2]=0;
        rgba[4*i+3]=(unsigned char)i;
        data[i]=0x0200ff;
    }
    assert(raster_region(dst,0,0,256,1,0,0,256,1,(RasterImage){256,1,rgba,sizeof rgba}));
    for(unsigned a=0;a<256;a++){
        // Two independent roundings give a distinctive step at 64, 128 and 192.
        unsigned red=(a<64||(a>=128&&a<192))?2:1;
        assert(data[a]==((red<<16)|(a<<8)|(255-a)));
    }
}

static void test_sprites(void){
    const unsigned char rgba[]={255,0,0,255, 0,255,0,128,
                                0,0,255,255, 255,0,255,0};
    RasterImage img={2,2,rgba,sizeof rgba};
    uint32_t data[10];
    for(int i=0;i<10;i++) data[i]=0x12345678;
    uint32_t rows[32]={0};
    MemorySurface tall={{rows,1,32,1},0,true};
    Raster2D strip={1,32,0,0,{&tall,acquire}};
    remaining_polls=1;
    assert(!raster_region(strip,0,0,1,32,0,0,1,1,img));
    assert(rows[15]==0xff0000&&rows[16]==0&&rows[31]==0);
    remaining_polls=-1;
    assert(raster_region(strip,0,0,1,32,0,0,1,1,img)&&rows[31]==0xff0000);
    MemorySurface m={{data,3,2,5},0,true};
    Raster2D dst={3,2,1,0,{&m,acquire}};
    // Leftmost column clipped. Transparent pixels preserve even the spare byte.
    assert(raster_region(dst,0,0,4,2,0,0,2,2,img));
    assert(data[0]==0xff0000&&data[1]==0x1aab3c&&data[2]==0x1aab3c);
    assert(data[5]==0xff&&data[6]==0x12345678&&data[7]==0x12345678);
    assert(raster_region(dst,INT32_MIN,0,1,1,0,0,1,1,img));
    assert(!raster_region(dst,0,0,4,2,1,0,2,2,img)&&m.requests==1);
    const unsigned char ids[]={99,2,1,0,99,0,3,2};
    assert(raster_tilemap(dst,0,0,4,2,1,1,1,1,img,ids,sizeof ids));
    assert(data[0]==0xff&&data[1]==0x0dd51e&&data[2]==0xff0000);
    assert(data[5]==0xff0000&&data[6]==0x12345678&&data[7]==0xff);
    for(int i=0;i<10;i++) if(i%5>=3) assert(data[i]==0x12345678);
    uint32_t before[10];
    memcpy(before,data,sizeof data);
    dst.cam_x=0;
    const unsigned char bad[]={0,0,0,2,1,99};
    assert(!raster_tilemap(dst,0,0,3,2,1,1,1,1,img,bad,sizeof bad));
    assert(m.requests==2&&!memcmp(data,before,sizeof data));
    m.ready=false;
    assert(!raster_region(dst,0,0,3,2,0,0,2,2,img));
    m.ready=true;
    m.view.stride=2;
    assert(!raster_region(dst,0,0,3,2,0,0,2,2,img));
    assert(!memcmp(data,before,sizeof data));
    puts("2D: alpha, orientation, clipping, pitch, tile culling and atomic failures OK");
}

static void test_shapes(void){
    enum { W=9,H=7,PITCH=12 };
    uint32_t buf[H*PITCH];
    for(int i=0;i<H*PITCH;i++) buf[i]=0xdeadbeef;
    MemorySurface m={{buf,W,H,PITCH},0,true};
    Raster2D d={W,H,10,-3,{&m,acquire}};
    assert(!raster_hud_rect(d,-1,0,2,2,1));
    assert(!raster_hud_rect(d,8,6,2,1,1));
    assert(!raster_rect(d,10,-3,0,1,0));
    assert(!raster_circle(d,10,-3,-1,0));
    assert(!raster_line(d,10,-3,11,-2,0x1000000));
    assert(raster_rect(d,INT32_MIN,0,2,2,1));
    assert(raster_circle(d,INT32_MAX,0,1,1));
    assert(raster_line(d,0,0,2,3,1)&&m.requests==0);
    assert(raster_hud_rect(d,0,0,W,H,0));
    assert(raster_rect(d,8,-4,5,3,0x123456));
    assert(raster_hud_rect(d,8,6,1,1,7));
    assert(raster_circle(d,10,0,2,0xff0000)&&m.requests==4);
    for(int y=0;y<H;y++) for(int x=0;x<W;x++){
        uint32_t expected=x<3&&y<2?0x123456:0;
        if(x==8&&y==6) expected=7;
        if(x*x+(y-3)*(y-3)<=4) expected=0xff0000;
        assert(buf[y*PITCH+x]==expected);
    }
    assert(raster_circle(d,18,-3,0,19)&&buf[8]==19);
    d.cam_x=d.cam_y=0;
    for(int reverse=0;reverse<2;reverse++){
        assert(raster_hud_rect(d,0,0,W,H,0));
        assert(reverse?raster_line(d,7,0,4,6,1):raster_line(d,4,6,7,0,1));
        for(int y=0;y<H;y++) for(int x=0;x<W;x++)
            assert(buf[y*PITCH+x]==(uint32_t)(x==7-(y+1)/2));
    }
    assert(raster_line(d,INT32_MIN,INT32_MIN,INT32_MAX,INT32_MAX,5));
    for(int i=0;i<H;i++) assert(buf[i*PITCH+i]==5);
    assert(raster_line(d,8,6,8,6,6)&&buf[6*PITCH+8]==6);
    d.cam_x=INT32_MIN;
    d.cam_y=INT32_MAX;
    assert(raster_circle(d,INT32_MIN,INT32_MAX,INT32_MAX,3));
    m.ready=false;
    assert(!raster_hud_rect(d,0,0,2,1,1));
    m.ready=true;
    m.view.stride=W-1;
    assert(!raster_line(d,INT32_MIN,INT32_MAX,INT32_MIN,INT32_MAX,2));
    for(int y=0;y<H;y++) for(int x=0;x<PITCH;x++)
        assert(buf[y*PITCH+x]==(x<W?3u:0xdeadbeef));
    puts("Shapes: HUD, camera, disk, endpoints, reversal, I32, padding and failures OK");
}

static int mask_calls;
static bool mock_text(const char *text,int w,int h,TextMask *out){
    static const unsigned char values[]={0,128,255,42};
    mask_calls++;
    assert(w==3&&h==1);
    if(*text=='!') return false;
    *out=(TextMask){values,3,1,*text=='?'?2:4};
    return true;
}

static void test_text(void){
    uint32_t data[12];
    for(int i=0;i<12;i++) data[i]=0x102030;
    MemorySurface m={{data,4,2,6},0,true};
    Raster2D d={4,2,INT32_MIN,INT32_MAX,{&m,acquire}};
    assert(!raster_label(d,4,1,0,"a",mock_text));
    assert(!raster_label(d,1,1,-1,"a",mock_text));
    assert(!raster_label(d,1,1,0,"\xc0\x80",mock_text));
    assert(!raster_label(d,1,1,0,"\xed\xa0\x80",mock_text));
    assert(!raster_label(d,1,1,0,"\xf0\x90",mock_text));
    assert(raster_label(d,1,1,0,"",mock_text));
    char limit[8194];
    memset(limit,'x',8193);limit[8193]=0;
    assert(!raster_label(d,1,1,0,limit,mock_text)&&mask_calls==0);
    assert(!raster_label(d,1,1,0,"!",mock_text));
    assert(!raster_label(d,1,1,0,"?",mock_text)&&m.requests==0);
    assert(raster_label(d,1,1,0xf0e0d0,"\xc5\x91\xc5\xb1",mock_text));
    for(int i=0;i<12;i++)
        assert(data[i]==(i==8?0x808080u:i==9?0xf0e0d0u:0x102030u));
    limit[8192]=0;
    assert(raster_label(d,1,1,0,limit,mock_text));
    m.ready=false;
    assert(!raster_label(d,1,1,0,"x",mock_text));
    puts("Label: UTF-8, byte limit, HUD, mask stride and alpha OK");
}

typedef struct {
    WindowState *s;
    int opens,polls,releases,destroys;
    bool reject,drop_focus,fullscreen;
} FakeWindow;

static bool fake_open(void *ctx){
    FakeWindow *f=ctx;
    f->opens++;
    window_focus(f->s,true);
    return !f->reject;
}
static bool fake_poll(void *ctx){
    FakeWindow *f=ctx;
    if(++f->polls==1){
        assert(window_key(f->s,27,true)&&window_key(f->s,27,false));
        assert(window_key(f->s,'R',true)&&window_key(f->s,'R',false));
        assert(window_key(f->s,'W',true));
        window_motion(f->s,12,-7);
    }
    return f->polls<3;
}
static bool fake_fullscreen(void *ctx,bool enabled){
    FakeWindow *f=ctx;
    if(f->reject) return false;
    f->fullscreen=enabled;
    window_changed(f->s);
    return true;
}
static bool fake_capture(void *ctx,bool enabled){
    FakeWindow *f=ctx;
    if(!enabled) f->releases++;
    else if(f->drop_focus) window_focus(f->s,false);
    return true;
}
static void fake_destroy(void *ctx){
    FakeWindow *f=ctx;
    f->destroys++;
    window_closed(f->s);
}

static void test_window(void){
    FakeWindow f={0};
    WindowState s={.width=600,.height=400,
        .host={&f,fake_open,fake_poll,fake_fullscreen,fake_capture,fake_destroy}};
    f.s=&s;
    f.reject=true;
    assert(!window_open(&s)&&!s.focused&&!s.opened);
    f.reject=false;
    assert(window_open(&s)&&window_open(&s)&&f.opens==2);
    WindowView v=window_view(&s,1920,1080);
    assert(v.left==150&&v.top==0&&v.width==1620&&v.height==1080);
    window_pointer(&s,v,960,540,true,true);
    assert(s.x==300&&s.y==200&&s.left&&s.right);
    window_pointer(&s,v,1770,540,true,true);
    assert(s.x==-1&&!s.left&&!s.right);
    v=window_view(&s,600,801);
    assert(v.top==200&&v.height==400);
    window_pointer(&s,v,599,599,true,false);
    assert(s.x==599&&s.y==399&&s.left&&!s.right);
    window_changed(&s);
    assert(!s.left&&s.x==-1);
    window_pointer(&s,window_view(&s,0,0),0,0,true,true);
    assert(s.x==-1&&s.y==-1);
    assert(window_capture(&s,true)&&window_poll(&s));
    assert(s.dx==12&&s.dy==-7&&window_down(&s,27)&&window_down(&s,'R'));
    assert(window_poll(&s)&&!s.dx&&!s.dy&&!window_down(&s,27)&&!window_down(&s,'R'));
    assert(window_down(&s,'W')&&!window_key(&s,256,true)&&!window_down(&s,-1));
    window_focus(&s,false);
    assert(!s.captured&&f.releases==1&&!window_key(&s,'A',true));
    window_focus(&s,true);
    assert(!window_down(&s,'W'));
    f.reject=true;
    assert(!window_toggle(&s)&&!s.fullscreen);
    f.reject=false;
    assert(window_capture(&s,true)&&window_toggle(&s));
    assert(f.fullscreen&&s.fullscreen&&!s.captured&&f.releases==2);
    assert(window_toggle(&s)&&!f.fullscreen&&!s.fullscreen);
    f.drop_focus=true;
    assert(!window_capture(&s,true)&&!s.captured&&f.releases==3);
    f.drop_focus=false;
    window_focus(&s,true);
    assert(window_capture(&s,true)&&!window_poll(&s));
    assert(s.closed&&!s.captured&&f.releases==4&&!window_poll(&s)&&f.polls==3);
    window_destroy(&s);
    window_destroy(&s);
    assert(!window_open(&s)&&f.destroys==1);
    puts("Window: lifecycle, viewport, focus, taps, motion, fullscreen and close OK");
}

static void check_input(void){
    WindowState s={.focused=true,.width=600,.height=400};
    InputState *in=&s.input;
    assert(!input_bind(in,-1,0,65)&&!input_bind(in,64,0,65));
    assert(!input_bind(in,0,4,65)&&!input_bind(in,0,1,336));
    assert(input_bind(in,0,0,'A')&&input_bind(in,0,1,256));
    assert(input_bind(in,0,2,284)&&input_bind(in,0,3,'A'));
    window_key(&s,'A',true);
    assert(in->pressed['A']&&in->started[0]&&input_action(in,0));
    input_begin(in);
    window_key(&s,'A',true);
    window_pointer(&s,(WindowView){0,0,600,400},1,2,true,false);
    window_key(&s,'A',false);
    assert(!in->pressed['A']&&in->released['A']&&!in->started[0]&&!in->ended[0]);
    int axes[]={-32768,32767,8000,-7999,30,255};
    input_pad(in,0,true,0x1000,axes);
    window_leave(&s);
    assert(!in->ended[0]&&input_action(in,0)&&in->connected[0]);
    assert(in->axis[0][0]==-1000&&in->axis[0][1]==1000&&in->axis[0][2]==0);
    assert(!in->axis[0][3]&&!in->axis[0][4]&&in->axis[0][5]==1000);
    input_pad(in,0,false,0,NULL);
    assert(in->ended[0]&&!input_action(in,0)&&!in->axis[0][1]);
    input_pad(in,3,true,0x8000,axes);
    assert(in->held[335]);
    input_utf16(in,0xd83d);
    input_begin(in);
    input_utf16(in,0xde03);
    input_utf16(in,0x151);
    input_utf16(in,0xd800);
    input_utf16(in,'a');
    input_utf16(in,0xdc00);
    input_utf16(in,13);
    assert(in->count==5&&in->text[0]==0x1f603&&in->text[1]==0x151);
    assert(in->text[2]==0xfffd&&in->text[3]=='a'&&in->text[4]==0xfffd);
    for(int i=0;i<130;i++) input_utf16(in,'x');
    assert(in->overflow&&in->count==128);
    window_focus(&s,false);
    assert(!in->held[335]&&!in->overflow&&!in->count&&!in->connected[3]);
    window_focus(&s,true);
    window_key(&s,'A',true);
    window_key(&s,'A',false);
    assert(in->started[0]&&in->ended[0]&&!input_action(in,0));
    assert(input_bind(in,0,1,0));
    puts("Input: shared actions, text, edges, focus and gamepads OK");
}

int main(void){
    check_input();
    test_window();
    test_text();
    test_shapes();
    test_alpha_ramp();
    test_sprites();
    test_simd();
    test_profiles();
    test_surface();
    Fake f={0};
    FrameHost h={&f,clock_read,wait_ticks,pump,show};
    FrameView v={pixels,2,2,3};
    FrameClock s;
    assert(!frame_start(&s,&h,59));
    assert(frame_start(&s,&h,60000));
    assert(frame_next(&s,&h,v)==16&&f.waits==2);
    f.time+=600;
    assert(frame_next(&s,&h,v)==17&&f.time==2000);
    assert(frame_next(&s,&h,v)==17);
    f.time+=6000;
    assert(frame_next(&s,&h,v)==100&&f.waits==4);
    assert(frame_next(&s,&h,v)==16&&f.time==10000);
    f.closed=true;
    assert(frame_next(&s,&h,v)==0&&f.shown==5);
    f=(Fake){0};
    assert(frame_start(&s,&h,60000));
    assert(frame_next(&s,&h,(FrameView){pixels,2,2,1})==-1&&f.waits==0);
    f.fail_clock=true;
    assert(frame_next(&s,&h,v)==-1);
    f.fail_clock=false;
    f.fail_wait=true;
    assert(frame_next(&s,&h,v)==-1&&f.pumps==0);
    f.fail_wait=false;
    f.fail_show=true;
    assert(frame_next(&s,&h,v)==-1&&f.shown==1);
    f.time=INT64_MAX;
    assert(frame_start(&s,&h,60000)&&frame_next(&s,&h,v)==-1);
    puts("Frame host OK");
    return 0;
}
