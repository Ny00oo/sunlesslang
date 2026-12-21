// Link the real adapter to a test entry point, sending only local window messages.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "winhost.h"

int sunless_main(int argc,char **argv){
    (void)argc;
    (void)argv;
    if(win_frame()<=0) return 1;
    HWND window=GetActiveWindow();
    if(!window) return 2;
    SetFocus(window);
    const int keys[]={VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,'W','A','S','D','R',VK_SPACE,VK_ESCAPE};
    for(size_t i=0;i<sizeof keys/sizeof *keys;i++){
        PostMessageW(window,WM_KEYDOWN,keys[i],0);
        if(win_frame()<=0||!win_down(keys[i])) return 3;
        PostMessageW(window,WM_KEYUP,keys[i],0);
        if(win_frame()<=0||win_down(keys[i])) return 4;
    }
    // A quick tap between frames is visible for one poll, never two.
    PostMessageW(window,WM_KEYDOWN,'R',0);
    PostMessageW(window,WM_KEYUP,'R',0);
    if(win_frame()<=0||!win_down('R')||win_frame()<=0||win_down('R')) return 9;
    SendMessageW(window,WM_KEYDOWN,'W',0);
    SetFocus(NULL);
    SendMessageW(window,WM_KEYDOWN,'A',0);
    SetFocus(window);
    if(win_down('W')||win_down('A')||win_down(-1)||win_down(256)) return 5;
    if(!win_rect(599,399,1,1,0xffffff)||win_rect(599,399,2,1,0)) return 6;
    // Sample the back buffer directly, even on an invisible CI desktop.
    const unsigned char rgba[]={255,0,0,255, 0,255,0,128,
                                0,0,255,255, 255,0,255,0};
    if(!win_rect(0,0,80,80,0x102030)||
       !win_sprite(0,0,40,40,2,2,rgba,sizeof rgba)) return 10;
    if(win_pixel(5,5)!=RGB(255,0,0)||win_pixel(5,35)!=RGB(0,0,255)||
       win_pixel(35,35)!=RGB(16,32,48)) return 11;
    COLORREF mixed=win_pixel(35,5);
    if(GetRValue(mixed)>9||GetGValue(mixed)<142||GetGValue(mixed)>145||
       GetBValue(mixed)>25) return 12;
    if(win_sprite(0,0,1,1,2,2,rgba,15)||win_sprite(0,0,1,1,UINT64_MAX,2,rgba,16)||
       win_sprite(599,399,2,2,2,2,rgba,16)) return 13;
    if(!win_label(1,45,0xffbb33,"M8.2")||win_label(-1,0,0,"bad")) return 14;
    bool ink=false;
    for(int y=45;y<75;y++) for(int x=1;x<70;x++){
        COLORREF c=win_pixel(x,y);
        if(c==RGB(255,255,255)) return 15;
        if(GetRValue(c)>180&&GetGValue(c)>100&&GetBValue(c)<100) ink=true;
    }
    if(!ink||win_pixel(1,45)!=RGB(16,32,48)) return 16;
    puts("Sprite pixels: orientation, RGBA, alpha, scale, bounds and transparent text OK");
    Sleep(90);
    int dt=win_frame();
    if(dt<75) return 7;
    PostMessageW(window,WM_CLOSE,0,0);
    if(win_frame()!=0||win_frame()!=0) return 8;
    printf("Engine2D: 11 keys, focus loss, clipping bounds, close and delayed dt (%d ms) OK\n",dt);
    return 0;
}
