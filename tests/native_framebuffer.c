/* Real C rendering paths, ordinary memory surrounded by sentinel pixels. */
#include "../native/scene.h"
#include <assert.h>
#include <stdio.h>

enum { PAD=7, PITCH=W+PAD, MARK=0x5aa5a55a };
static U32 canvas[PITCH*H+2], result[PITCH*H+2];

static void test_stride(unsigned fmt,unsigned stride){
    Display d={0x80000000,4ULL*stride*H,W,H,stride,fmt};
    for(unsigned i=0;i<PITCH*H+2;i++) canvas[i]=result[i]=MARK;
    FrameSurface s={canvas+1,W,H,PITCH};
    landscape(s,d);
    dot(s,-1,0,1);
    dot(s,W,H-1,1);
    dot(s,0,H,1);
    dot(s,0,-1,1);
    U32 hash;
    assert(present(d,result+1,(FrameView){s.pixels,W,H,PITCH},&hash));
    assert(result[0]==MARK && result[1+stride*H]==MARK);
    assert(canvas[0]==MARK && canvas[1+PITCH*H]==MARK);
    for(unsigned y=0;y<H;y++){
        for(unsigned x=0;x<W;x++){
            U32 rgb=canvas[1+PITCH*y+x];
            U32 dst=result[1+stride*y+x];
            assert(rgb!=MARK && dst!=MARK);
            assert((dst&0xff00)==(rgb&0xff00));
            assert((dst&255)==(fmt?(rgb&255):(rgb>>16)));
            assert((dst>>16)==(fmt?(rgb>>16):(rgb&255)));
        }
        for(unsigned x=W;x<PITCH;x++) assert(canvas[1+PITCH*y+x]==MARK);
        for(unsigned x=W;x<stride;x++) assert(result[1+stride*y+x]==MARK);
    }
    assert(canvas[1+285*PITCH+167]==0xf15f63);
}

static void rejected(Display d){
    U32 guard=MARK,hash=0;
    assert(!present(d,&guard,(FrameView){canvas,W,H,PITCH},&hash));
    assert(guard==MARK && !hash);
}

int main(void){
    for(unsigned fmt=0;fmt<2;fmt++){
        test_stride(fmt,W);
        test_stride(fmt,PITCH);
    }
    Display d={0x80000000,4ULL*W*H,W,H,W,1};
    d.bytes--; rejected(d); d.bytes++;
    d.width++; rejected(d); d.width--;
    d.format=2; rejected(d); d.format=1;
    d.base=LIMIT-PAGE; rejected(d);
    d.base=BASE; rejected(d);
    d.base=0x80000001; rejected(d);
    d.base=0x80000000; d.stride=UINT32_MAX; rejected(d);
    d.stride=W; d.height=0; rejected(d);
    d.height=H; d.bytes=UINT64_MAX; rejected(d);
    puts("Framebuffer RGB/BGR, tight and padded rows, guards and bounds OK");
}
