// Link the real adapter to a test entry point, sending only local window messages.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "winhost.h"
#include <string.h>

int sunless_main(int argc,char **argv){
    (void)argc;
    (void)argv;
    if(win_frame()<=0) return 1;
    HWND window=GetActiveWindow();
    if(!window) return 2;
    SetFocus(window);
    SendMessageW(window,WM_MOUSEMOVE,0,MAKELPARAM(599,399));
    if(win_mouse_x()!=599||win_mouse_y()!=399||win_button(1)||win_button(2)) return 17;
    SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(124,67));
    if(!win_button(1)||win_button(2)||win_mouse_x()!=124||win_mouse_y()!=67) return 18;
    SendMessageW(window,WM_RBUTTONDOWN,MK_LBUTTON|MK_RBUTTON,MAKELPARAM(124,67));
    if(!win_button(1)||!win_button(2)||win_button(3)) return 19;
    SendMessageW(window,WM_LBUTTONUP,MK_RBUTTON,MAKELPARAM(125,68));
    if(win_button(1)||!win_button(2)) return 20;
    SendMessageW(window,WM_RBUTTONUP,0,MAKELPARAM(125,68));
    if(win_button(2)) return 21;
    SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(600,0));
    if(win_button(1)||win_mouse_x()!=-1) return 22;
    SendMessageW(window,WM_MOUSEMOVE,MK_RBUTTON,MAKELPARAM(10,10));
    SendMessageW(window,WM_MOUSELEAVE,0,0);
    if(win_mouse_y()!=-1||win_button(2)) return 23;
    SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(44,55));
    SetFocus(NULL);
    SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(33,22));
    SetFocus(window);
    if(win_button(1)||win_mouse_x()!=-1||win_mouse_y()!=-1) return 24;
    puts("Mouse: coordinates, both buttons, leave and focus loss OK");
    const char *files[]={"examples/engine2d/audio/bell.wav","examples/engine2d/audio/chime.ogg",
                         "examples/engine2d/audio/orbit.mid",NULL,"examples/engine2d/audio/ember_vale.mid"};
    for(int i=0;i<5;i++){
        if(!files[i]) continue; // slot 3 is reserved for the GM patch tests
        unsigned char buf[16384];
        FILE *file=fopen(files[i],"rb");
        if(!file) return 28;
        size_t n=fread(buf,1,sizeof buf,file);
        fclose(file);
        if(n==sizeof buf||!win_load(i,buf,n)) return 29+i;
        if(win_load(i,buf,n/2)||win_load(8,buf,n)) return 31;
        memset(buf,0,n);
    }
    if(!win_audio_test()||win_tone(39,100)||win_tone(4001,10)||
       win_tone(440,0)||win_tone(440,1001)) return 25;
    puts("GM: 128 distinct programs + 47 drums, program isolation, one-shot, choke and mute OK");
    puts("MIDI: SMF 0/1, tempo, loop boundary, independent music and SFX gains OK");
    ULONGLONG start=GetTickCount64();
    if(!win_tone(400,1000)||win_frame()<=0||GetTickCount64()-start>=500) return 26;
    if(!win_tone(880,95)||!win_tone(440,45)||!win_tone(165,280)) return 27;
    puts("Audio: WAV + OGG sum, eight voices, PCM tones, clipping and nonblocking frame OK");
    const int keys[]={VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,'W','A','S','D','R','P','M','N',VK_SPACE,VK_ESCAPE};
    for(size_t i=0;i<sizeof keys/sizeof *keys;i++){
        PostMessageW(window,WM_KEYDOWN,keys[i],0);
        if(win_frame()<=0||!win_down(keys[i])) return 3;
        PostMessageW(window,WM_KEYUP,keys[i],0);
        if(win_frame()<=0||win_down(keys[i])) return 4;
    }
    RECT before,after,client;
    MONITORINFO mi={0};
    mi.cbSize=sizeof mi;
    if(!GetWindowRect(window,&before)||
       !GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&mi)) return 36;
    SendMessageW(window,WM_KEYDOWN,VK_F11,0);
    SendMessageW(window,WM_KEYDOWN,VK_F11,1L<<30);
    if(win_frame()<=0||!GetWindowRect(window,&after)||!EqualRect(&after,&mi.rcMonitor)||
       !GetClientRect(window,&client)||(GetWindowLongW(window,GWL_STYLE)&WS_CAPTION)) return 37;
    int w=client.right,h=client.bottom;
    SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(w/2,h/2));
    if(abs(win_mouse_x()-300)>1||abs(win_mouse_y()-200)>1||!win_button(1)) return 38;
    if(w*2!=h*3){
        SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(w-1,h-1));
        if(win_mouse_x()!=-1||win_button(1)) return 39;
    }
    SendMessageW(window,WM_SYSKEYDOWN,VK_RETURN,1L<<29);
    if(win_frame()<=0||!GetWindowRect(window,&after)||!EqualRect(&before,&after)||
       !win_toggle_fullscreen()||!win_toggle_fullscreen()) return 40;
    puts("Fullscreen: F11, Alt+Enter, monitor bounds, mouse mapping and restore OK");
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
    WinImage img={2,2,rgba,sizeof rgba};
    if(!win_camera(105,60)||!win_rect(100,50,80,80,0x102030)||
       !win_region(100,60,10,10,0,1,1,1,img)||
       win_pixel(4,2)!=RGB(0,0,255)||win_pixel(5,2)!=RGB(16,32,48)||
       win_region(0,0,4,4,1,0,2,1,img)||win_region(0,0,1,1,-1,0,1,1,img)) return 32;
    if(!win_sprite(105,70,20,20,2,2,rgba,16)||win_pixel(1,11)!=RGB(255,0,0)||
       !win_hud_rect(1,11,1,1,0x123456)||win_pixel(1,11)!=RGB(18,52,86)) return 33;
    // The bad first ID must only be read when its column enters the viewport.
    const unsigned char ids[]={255,0,2, 255,2,0};
    if(!win_tilemap(90,60,3,2,1,1,10,10,img,ids,6)||
       win_pixel(4,0)!=RGB(255,0,0)||win_pixel(5,0)!=RGB(0,0,255)||
       win_pixel(0,10)!=RGB(0,0,255)||win_pixel(14,19)!=RGB(255,0,0)||
       win_tilemap(90,60,3,2,1,1,10,10,img,ids,5)||
       win_tilemap(90,60,3,2,3,1,10,10,img,ids,6)||
       !win_camera(99,60)||win_tilemap(90,60,3,2,1,1,10,10,img,ids,6)) return 34;
    if(!win_camera(INT32_MIN,INT32_MAX)||
       !win_rect(INT32_MAX,INT32_MIN,INT32_MAX,4,0)||
       !win_tilemap(INT32_MAX,0,3,2,1,1,INT32_MAX,10,img,ids,6)) return 35;
    puts("World: atlas, camera, fixed HUD, tile culling, invalid input and extreme bounds OK");
    // The guard is behind the middle of a sliding panel, then visible.
    const char *map[]={"1111111","1001001","1004001","1001001","1111111"};
    for(int j=0;j<5;j++) if(win_ray("Row",(int[]){j},map[j])!=1) return 41;
    char art[257];memset(art,'8',256);art[256]=0;
    int view[]={1500,2500,0},enemy[]={5500,2500,900,0};
    int aim[]={1500,2500,0,5500,2500};
    if(win_ray("View",view,NULL)!=1||win_ray("Billboard",enemy,art)!=0||
       win_ray("Aim",aim,NULL)||win_ray("Clear",(int[]){1500,1500,5500,1500},NULL)) return 42;
    if(win_ray("Door",(int[]){4,400},NULL)!=1||win_ray("Aim",aim,NULL)||
       win_ray("Door",(int[]){4,600},NULL)!=1||win_ray("Aim",aim,NULL)<=0||
       win_ray("Free",(int[]){3500,2500},NULL)) return 43;
    if(win_ray("Door",(int[]){4,1000},NULL)!=1||!win_ray("Free",(int[]){3500,2500},NULL)||
       win_ray("View",view,NULL)!=1||win_ray("Billboard",enemy,art)<=0||
       win_ray("Billboard",enemy,art)!=0||win_ray("Present",(int[]){1},NULL)!=1) return 44;
    if(win_ray("Door",(int[]){4,1001},NULL)!=-1||win_ray("Row",(int[]){0},"X00")!=-1||
       win_ray("View",(int[]){INT32_MAX,0,0},NULL)!=-1) return 45;
    // At depth 4 a 900-unit target spans 45 pixels, or 58 at 130% zoom.
    if(win_ray("Scope",(int[]){1500,2500,0,130,1},NULL)!=1||
       win_ray("Billboard",enemy,art)!=58*58||win_ray("Aim",aim,NULL)!=4001||
       win_ray("Present",(int[]){0},NULL)!=1||win_ray("View",view,NULL)!=1||
       win_ray("Billboard",enemy,art)!=45*45||
       win_ray("Scope",(int[]){1500,2500,0,141,1},NULL)!=-1||
       win_ray("Scope",(int[]){1500,2500,0,130,2},NULL)!=-1) return 46;
    puts("Ray: DDA, doors, depth, scope projection, aim and input bounds OK");
    Sleep(90);
    int dt=win_frame();
    if(dt<75) return 7;
    PostMessageW(window,WM_CLOSE,0,0);
    if(win_frame()!=0||win_frame()!=0) return 8;
    printf("Engine2D: 12 keys, focus loss, clipping bounds, close and delayed dt (%d ms) OK\n",dt);
    return 0;
}
