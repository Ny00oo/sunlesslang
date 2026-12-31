#pragma once
#include "hal.h"
#include "../runtime/storage/save.h"

/* Identical assertions on the hosted RAM fixture and the QEMU kernel.
   Storage must be an empty disposable namespace. */
static inline unsigned hal_contract(HalServices svc,Store files){
#define VERIFY(x) do { if(!(x)) return __LINE__; } while(0)
    _Alignas(16) Byte arena[96];
    Scratch scratch={arena,sizeof arena,0};
    Byte *p=scratch_take(&scratch,1,16);
    VERIFY(p && !p[0] && !scratch_take(&scratch,SIZE_MAX,2));
    memcpy(p,"abcde",6);
    memmove(p+1,p,6);
    VERIFY(strlen((char *)p)==6 && !memcmp(p,"aabcde",6));
    memmove(p,p+1,6);
    VERIFY(!memcmp(p,"abcde",6) && scratch_rewind(&scratch,0) && !p[1]);
    VERIFY(!scratch_rewind(&scratch,97) && !scratch_take(&scratch,97,1));
    const Byte letters[]={0xc5,0x91,0xc5,0xb1,0xf0,0x9f,0x8c,0x85};
    VERIFY(text_valid(letters,sizeof letters) && !text_valid(letters,7));
    VERIFY(!text_valid((const Byte *)"\xed\xa0\x80",3) && !text_valid((const Byte *)"\xc0\x80",2));
    U32 seed=1;
    VERIFY(game_random(&seed)==270369 && integer_sqrt(UINT64_MAX)==UINT32_MAX && integer_sqrt(15)==3);

    Hal h;
    InputQueue q={0};
    U32 pixels[]={0xff112233,2,99,3,4,99},target[]={0,0,9,0,0,9};
    Display d={0x80000000,24,2,2,3,0};
    FrameSurface s={pixels,2,2,3},borrowed;
    VERIFY(hal_init(&h,svc,d,target,s,&q,files));
    FrameHost host=hal_host(&h);
    FrameSource source=hal_source(&h);
    FrameClock clock;
    FrameView v={pixels,2,2,3};
    VERIFY(source.acquire(source.context,&borrowed) && borrowed.pixels==pixels && borrowed.stride==3);
    VERIFY(!host.present(&h,(FrameView){pixels,2,2,1}));
    VERIFY(!host.present(&h,(FrameView){pixels+1,2,2,3}));
    VERIFY(!frame_start(&clock,&host,0) && frame_start(&clock,&host,HAL_HZ));
    VERIFY(!host.wait(&h,-1,HAL_HZ) && !host.wait(&h,1,0));
    VERIFY(frame_next(&clock,&host,v)>0 && clock.previous>=HAL_HZ/60);
    VERIFY(target[0]==0x332211 && target[4]==0x40000 && target[2]==9 && target[5]==9);
    pixels[0]=0; pixels[4]=1;
    hal_rows(&h,1,2);
    VERIFY(target[0]==0x332211 && target[4]==0x10000 && target[5]==9);
    enqueue(&q,30,false,false);
    VERIFY(hal_pump(&h) && window_down(&h.window,'A'));
    hal_focus(&h,false);
    enqueue(&q,KEY_SPACE,false,false);
    VERIFY(hal_pump(&h) && !window_down(&h.window,'A'));
    hal_focus(&h,true);
    VERIFY(hal_pump(&h) && h.event.kind==RESET && !window_down(&h.window,32));
    enqueue(&q,9,true,false);enqueue(&q,1,true,false);enqueue(&q,0,true,false);
    VERIFY(hal_pump(&h) && h.window.left && h.window.x==1);
    q.lost=true;
    VERIFY(hal_pump(&h) && !h.window.left && h.event.kind==RESET);

    U32 size=0;
    VERIFY(hal_read(&h,"item",arena,96,&size)==MISSING);
    VERIFY(hal_write(&h,"../item",letters,1,CREATE_ONLY)==DENIED);
    VERIFY(hal_write(&h,"item",letters,8,CREATE_ONLY)==FS_OK);
    VERIFY(hal_write(&h,"item",letters,1,CREATE_ONLY)==EXISTS);
    VERIFY(hal_write(&h,"item",letters,QUOTA+1,REPLACE_FILE)==FULL);
    VERIFY(hal_read(&h,"item",arena,7,&size)==FULL);
    VERIFY(hal_read(&h,"item",arena,96,&size)==FS_OK && size==8 && !memcmp(arena,letters,8));
    VERIFY(hal_write(&h,"item",letters,4,REPLACE_FILE)==FS_OK);
    VERIFY(hal_read(&h,"item",arena,96,&size)==FS_OK && size==4 && !memcmp(arena,letters,4));
    VERIFY(hal_write(&h,"item",NULL,0,REMOVE_FILE)==FS_OK);
    VERIFY(hal_read(&h,"item",arena,96,&size)==MISSING);
    SaveScope scope={{1},96};
    SaveView view={{letters,8},7,1},loaded;
    VERIFY(save_encode(&scope,view,arena,sizeof arena)==SAVE_CANCELLED);
    VERIFY(hal_codec_begin(&h,HAL_HZ) && !hal_codec_begin(&h,HAL_HZ));
    VERIFY(save_encode(&scope,view,arena,sizeof arena)==SAVE_OK);
    hal_codec_end(&h);
    VERIFY(hal_write(&h,"record",arena,SAVE_HEADER+8,CREATE_ONLY)==FS_OK);
    memset(arena,0,sizeof arena);
    VERIFY(hal_read(&h,"record",arena,sizeof arena,&size)==FS_OK && size==SAVE_HEADER+8);
    SaveBytes record={arena,size},empty={0};
    VERIFY(hal_codec_begin(&h,HAL_HZ));
    VERIFY(save_select(&scope,record,empty,&loaded)==SAVE_OK);
    VERIFY(loaded.generation==7 && loaded.payload.size==8 && !memcmp(loaded.payload.data,letters,8));
    scope.app[0]=2;
    VERIFY(save_select(&scope,record,empty,&loaded)==SAVE_FOREIGN);
    arena[SAVE_HEADER]^=1;
    VERIFY(save_select(&scope,record,empty,&loaded)==SAVE_INVALID);
    hal_codec_end(&h);
    VERIFY(hal_write(&h,"record",NULL,0,REMOVE_FILE)==FS_OK);
    window_destroy(&h.window);
    VERIFY(!source.acquire(&h,&borrowed) && !host.pump(&h) && !host.present(&h,v));
    VERIFY(hal_write(&h,"item",letters,1,CREATE_ONLY)==DENIED);
    svc.diagnose(svc.context,179);
#undef VERIFY
    return 0;
}
