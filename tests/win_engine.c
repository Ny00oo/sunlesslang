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
    Sleep(90);
    int dt=win_frame();
    if(dt<75) return 7;
    PostMessageW(window,WM_CLOSE,0,0);
    if(win_frame()!=0||win_frame()!=0) return 8;
    printf("Engine2D: 11 keys, focus loss, clipping bounds, close and delayed dt (%d ms) OK\n",dt);
    return 0;
}
