#include "watchdog.h"
// Link the real adapter to a test entry point, sending only local window messages.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "winhost.h"
#include <string.h>

static int check_point_shadows(void){
    // Looking down on the receiver, a horizontal occluder at y=40 projects
    // to the opposite side of the origin when the lamp at y=80 moves.
    const int camera[]={600,400,90,0,200,0,0,-900};
    const int floorFace[]={-180,0,-180,-180,0,180,180,0,180,180,0,-180,0x686868};
    const int roof[]={-14,40,-14,-14,40,14,14,40,14,14,40,-14,0xffffff};
    const int map[]={0,0,512,0,0};
    const int offsets[][2]={{110,0},{-110,0},{0,110},{0,-110},{80,0},{0,0}};
    for(int i=0;i<6;i++){
        int x=offsets[i][0],z=offsets[i][1];
        const int lamp[]={x,80,z,420,0xff0000,240};
        const int blue[]={-x,80,-z,420,0x0000ff,130};
        if(!win_draw3d(camera,8)||!win_draw3d(lamp,6)||!win_draw3d(blue,6)||
           !win_draw3d(map,5)||!win_draw3d(roof,13)||!win_draw3d(NULL,0)||
           !win_draw3d(floorFace,13)) return 95;
        COLORREF shadow=win_pixel(300-x,200+z);
        if(GetRValue(shadow)!=GetGValue(shadow)) return 96;
        if(i<5){
            COLORREF opposite=win_pixel(300+x,200-z);
            if(GetBValue(shadow)<=GetGValue(shadow)||GetRValue(opposite)<=GetGValue(opposite)||
               GetBValue(opposite)!=GetGValue(opposite)) return 97;
        }
    }
    // Look up at the ceiling (+Y). Change only the alpha of a textured
    // occluder between frames. Late lights are intentionally unshadowed.
    const int up[]={600,400,90,0,-200,0,0,900};
    const int ceiling[]={-90,0,-90,90,0,-90,90,0,90,-90,0,90,0x686868};
    const int lamp[]={0,-80,0,220,0xff0000,120};
    const int pane[]={-20,-40,-20,0,0,20,-40,-20,1000,0,
                       20,-40,20,1000,1000,-20,-40,20,0,1000,0xffffff};
    unsigned char rgba[]={255,255,255,255};
    WinImage img={1,1,rgba,sizeof rgba};
    for(int i=0;i<3;i++){
        rgba[3]=i==1?0:255;
        if(!win_draw3d(up,8)||(i<2&&!win_draw3d(lamp,6))||
           !win_draw3d(map,5)||!win_uv(pane,4,img)||!win_draw3d(NULL,0)||
           (i==2&&!win_draw3d(lamp,6))||!win_draw3d(ceiling,13)) return 98;
        COLORREF sample=win_pixel(300,200);
        if((GetRValue(sample)>GetGValue(sample))!=(i!=0)) return 99;
    }
    puts("Point shadows: six faces, seam, moving lights, independent colors, alpha, reset and late lights OK");
    return 0;
}

static int check_lighting(void){
    // Top-down, one world unit per pixel. The caster is 60 units above
    // the ground. Reversing the sun must move its shadow by 120 pixels.
    const int camera[]={600,400,90,0,200,0,0,-900};
    const int floorFace[]={-180,0,-90,-180,0,90,180,0,90,180,0,-90,0x808080};
    const int roof[]={-80,60,-20,-80,60,20,-40,60,20,-40,60,-20,0xffffff};
    int map[]={0,0,512,1000,0};
    const int lamp[]={0,40,0,75,0xff0000,120};
    const int blue[]={0,40,0,75,0x0000ff,120};
    const int invalid[]={0,40,0,-1,0xffffff,120};
    for(int pass=0;pass<2;pass++){
        if(!win_draw3d(camera,8)||win_draw3d(NULL,0)||!win_draw3d(map,5)||
           !win_draw3d(roof,13)||!win_draw3d(NULL,0)||!win_draw3d(floorFace,13)) return 88;
        int dark=GetRValue(win_pixel(pass?180:300,200));
        int lit=GetRValue(win_pixel(pass?300:180,200));
        if(dark<65||dark>70||lit<dark+35) return 89;
        map[3]=-map[3];
    }
    if(!win_draw3d(camera,8)||win_draw3d(invalid,6)||!win_draw3d(lamp,6)||
       !win_draw3d(blue,6)||!win_draw3d(floorFace,13)) return 90;
    COLORREF center=win_pixel(300,200),edge=win_pixel(400,200);
    if(GetRValue(center)<GetGValue(center)+50||GetBValue(center)!=GetRValue(center)||
       GetRValue(edge)!=GetGValue(edge)) return 91;
    if(!win_draw3d(camera,8)||!win_draw3d(floorFace,13)||win_pixel(300,200)!=edge) return 92;
    for(int i=0;i<8;i++) if(!win_draw3d(lamp,6)) return 93;
    if(win_draw3d(lamp,6)) return 94;
    puts("Lighting: cast shadow direction, point colors, falloff, pass reset and bounds OK");
    return 0;
}

int sunless_main(int argc,char **argv){
    if(argc>=2&&(!strcmp(argv[1],"--opengl")||!strcmp(argv[1],"--auto"))){
        win_renderer(!strcmp(argv[1],"--auto"));
        argc--;argv++;
    }
    bool require_pointer=argc==2&&!strcmp(argv[1],"--pointer");
    if(win_frame()<=0) return 1;
    if(argc==2&&!strcmp(argv[1],"--scaled")){
        HWND window=GetActiveWindow();
        RECT area;
        if(!window||!GetClientRect(window,&area)||area.right!=900||area.bottom!=600) return 101;
        SetFocus(window);
        SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(450,300));
        if(win_mouse_x()!=300||win_mouse_y()!=200) return 102;
        const int camera[]={600,400,90,0,0,0,0,0};
        const int front[]={-50,-50,100,0,50,100,50,-50,100,0xff0000};
        if(!win_draw3d(camera,8)||!win_draw3d(front,10)||!win_pixel(301,200)) return 103;
        COLORREF adjacent=win_pixel(301,200);
        if(!win_hud_rect(300,200,1,1,0xffffff)||win_pixel(300,200)!=RGB(255,255,255)||
           win_pixel(301,200)!=adjacent) return 104;
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"--terrain")){
        const int camera[]={600,400,90,0,0,0,0,0};
        const int front[]={-50,-50,100,0,50,100,50,-50,100,0xff0000};
        const int rear[]={-200,-200,200,-200,200,200,200,200,200,200,-200,200,0x0000ff};
        const int back[]={50,-50,100,0,50,100,-50,-50,100,0xffffff};
        const int clipped[]={-50,-50,100,0,50,-10,50,-50,100,0x00ff00};
        const int invalid[]={601,400,90,0,0,0,0,0};
        if(win_draw3d(front,10)||win_draw3d(invalid,8)||!win_rect(0,0,600,400,0)||
           !win_draw3d(camera,8)||!win_draw3d(back,10)||win_pixel(300,200)!=0) return 70;
        if(!win_draw3d(front,10)||GetRValue(win_pixel(300,200))<130||
           win_pixel(300,95)!=0||win_pixel(300,305)!=0) return 71;
        // Preserve occlusion when a translucent face switches to CPU shading.
        int translucent[]={-200,-200,200,-200,200,200,200,200,200,200,-200,200,(int)0x800000ffu};
        if(!win_draw3d(translucent,13)||GetBValue(win_pixel(300,200))||
           GetBValue(win_pixel(300,95))<60) return 119;
        if(!win_draw3d(camera,8)||!win_draw3d(front,10)) return 120;
        if(!win_draw3d(rear,13)||GetBValue(win_pixel(300,200))||
           GetBValue(win_pixel(300,95))<130) return 72;
        if(!win_draw3d(camera,8)||!win_draw3d(rear,13)||GetBValue(win_pixel(300,200))<130||
           !win_draw3d(front,10)||GetRValue(win_pixel(300,200))<130) return 73;
        if(!win_draw3d(clipped,10)||GetGValue(win_pixel(300,200))<130) return 74;
        if(!win_circle(300,200,3,0xffffff)||win_pixel(300,200)!=RGB(255,255,255)) return 75;
        // A constant-height wall recedes from Z=100 to 400: projected left edge
        // spans y=100..300 and right edge y=175..225.
        // At x=350 affine U would be .75 (green), perspective U is .43 (red).
        const unsigned char pixels[]={255,0,0,255, 0,255,0,255,
                                      0,0,255,255, 255,255,255,0};
        WinImage image={2,2,pixels,sizeof pixels};
        const int trapezoid[]={-50,-50,100,0,1000, -50,50,100,0,0,
                               200,50,400,1000,0, 200,-50,400,1000,1000,0xffffff};
        const int beyond[]={-500,-500,500,-500,500,500,500,500,500,500,-500,500,0xffff00};
        if(!win_rect(0,0,600,400,0)||!win_draw3d(camera,8)||
           !win_uv(trapezoid,4,image)||!win_draw3d(beyond,13)) return 84;
        COLORREF red=win_pixel(350,190),green=win_pixel(385,190);
        COLORREF blue=win_pixel(240,260),hole=win_pixel(385,210);
        printf("UV samples (BGR): %06lx %06lx %06lx %06lx\n",red,green,blue,hole);
        if(!GetRValue(red)||GetGValue(red)||!GetGValue(green)||GetRValue(green)||
           !GetBValue(blue)||GetRValue(blue)||!GetRValue(hole)||!GetGValue(hole)) return 85;
        // A clipped triangle with negative and repeated coordinates.
        const int clippedUV[]={-50,-50,100,-250,2100,0,50,-10,-250,2100,
                               50,-50,100,-250,2100,0xffffff};
        if(!win_draw3d(camera,8)||!win_uv(clippedUV,3,image)||
           !GetGValue(win_pixel(300,200))||GetRValue(win_pixel(300,200))) return 86;
        image.length--;
        if(win_uv(trapezoid,4,image)) return 87;
        puts("UV: perspective, RGBA orientation, cutout depth, clipping, repeat and size checks OK");
        int points=check_point_shadows();
        if(points) return points;
        int lighting=check_lighting();
        if(lighting) return lighting;
        puts("Sanctum projection, clipping, culling, depth order, depth reset and overlay OK");
        return 0;
    }
    HWND window=GetActiveWindow();
    if(!window) return 2;
    SetFocus(window);
    // A standalone click must remain observable until release or real leave.
    TRACKMOUSEEVENT track={sizeof track,TME_CANCEL|TME_LEAVE,window,0};
    TrackMouseEvent(&track);
    SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(455,305));
    track=(TRACKMOUSEEVENT){sizeof track,TME_QUERY,window,0};
    if(!TrackMouseEvent(&track)||(track.dwFlags&TME_LEAVE)||!win_button(1)) return 116;
    SendMessageW(window,WM_MOUSELEAVE,0,0);
    if(win_button(1)||win_mouse_x()!=-1) return 117;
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
    SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(30,40));
    SendMessageW(window,WM_SIZE,SIZE_RESTORED,MAKELPARAM(600,400));
    if(win_mouse_x()!=-1||win_button(1)) return 114;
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
        // Force a sticky cancellation in each decoder, then reuse the slot.
        if(!watch_start(0,0,1)||watch_charge(2)||win_load(i,buf,n)) return 119;
        watch_end();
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
    InputState *in=&win_input_window()->input;
    if(!input_bind(in,1,0,'A')) return 90;
    PostMessageW(window,WM_CHAR,0x151,0);
    PostMessageW(window,WM_CHAR,0xd83d,0);
    PostMessageW(window,WM_CHAR,0xde03,0);
    PostMessageW(window,WM_MOUSEWHEEL,MAKEWPARAM(0,120),0);
    PostMessageW(window,WM_KEYDOWN,'A',0);
    PostMessageW(window,WM_KEYUP,'A',0);
    if(win_frame()<=0||in->count<2||in->text[0]!=0x151||in->text[1]!=0x1f603||
       in->wheel!=120||!in->started[1]||!in->ended[1]||input_action(in,1)) return 91;
    if(win_frame()<=0||in->count||in->wheel||in->started[1]||in->ended[1]) return 92;
    puts("Input: Win32 Unicode, wheel and same-frame action tap OK");
    const int keys[]={VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,'W','A','S','D','R','P','M','N','C',VK_SPACE,VK_ESCAPE};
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
    // Exercise the real pointer on an interactive desktop, including focus loss.
    if(require_pointer&&GetForegroundWindow()!=window){
        ShowWindow(window,SW_RESTORE);
        SetForegroundWindow(window);
        for(int i=0;i<100&&GetForegroundWindow()!=window;i++){
            if(win_frame()<=0) return 115;
        }
    }
    if(GetForegroundWindow()==window){
        POINT c;
        if(!win_mouse_capture(true)||!GetCursorPos(&c)||
           !SetCursorPos(c.x+12,c.y-7)||win_frame()<=0||
           win_delta_x()!=12||win_delta_y()!=-7||win_delta_x()!=12) return 80;
        if(win_frame()<=0||win_delta_x()||win_delta_y()) return 81;
        SetFocus(NULL);
        if(win_mouse_capture(true)||win_delta_x()||win_delta_y()) return 82;
        SetFocus(window);
        if(!win_mouse_capture(true)||!win_mouse_capture(false)) return 83;
        puts("Mouse look: relative motion, frame reset, focus and release OK");
    }else{
        puts("Mouse look: skipped (test window not foreground)");
        if(require_pointer) return 115;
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
    if(mixed!=RGB(8,144,24)) return 12;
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
    // Check native primitives against an exact disk and both line directions.
    COLORREF gold=RGB(240,170,34),cyan=RGB(17,221,255);
    if(!win_rect(0,0,40,40,0)||!win_circle(10,10,5,0xf0aa22)) return 61;
    for(int y=4;y<=16;y++) for(int x=4;x<=16;x++){
        int dx=x-10,dy=y-10;
        if(win_pixel(x,y)!=(dx*dx+dy*dy<=25?gold:0)) return 62;
    }
    if(!win_circle(-2,0,3,0xf0aa22)||win_pixel(1,0)!=gold||win_pixel(2,0)!=0||
       !win_circle(30,30,0,0xf0aa22)||win_pixel(30,30)!=gold||win_pixel(31,30)!=0||
       win_circle(1,1,-1,0)||win_circle(1,1,1,0x1000000)||win_line(1,1,2,2,-1)) return 63;
    if(!win_line(24,18,20,10,0x11ddff)||win_pixel(20,10)!=cyan||win_pixel(22,14)!=cyan||
       win_pixel(24,18)!=cyan||win_pixel(23,14)!=0||!win_line(20,10,24,18,0xf0aa22)) return 64;
    for(int y=10;y<=18;y++) if(win_pixel(20+(y-9)/2,y)!=gold) return 65;
    if(!win_line(39,39,39,39,0x11ddff)||win_pixel(39,39)!=cyan||
       !win_line(-100,35,800,35,0x11ddff)||win_pixel(0,35)!=cyan||win_pixel(599,35)!=cyan||
       !win_line(599,400,599,-10,0xf0aa22)||win_pixel(599,399)!=gold||win_pixel(599,0)!=gold||
       !win_line(INT32_MIN,INT32_MIN,INT32_MAX,INT32_MAX,0x11ddff)||
       win_pixel(0,0)!=cyan||win_pixel(399,399)!=cyan) return 66;
    if(!win_camera(105,60)||!win_circle(105,60,8,0xf0aa22)||win_pixel(0,8)!=gold||
       !win_line(103,64,109,58,0x11ddff)||win_pixel(0,2)!=cyan||win_pixel(2,0)!=cyan||
       !win_camera(INT32_MIN,INT32_MAX)||!win_circle(INT32_MIN,INT32_MAX,INT32_MAX,0x11ddff)||
       !win_line(INT32_MAX,INT32_MIN,INT32_MAX,INT32_MAX,0)||win_pixel(599,399)!=cyan) return 67;
    puts("Shapes: filled circle, line endpoints, clipping, camera and I32 extremes OK");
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
    // HUD labels must ignore even the extreme camera above.
    if(!win_hud_rect(0,0,600,45,0x102030)||
       !win_label(1,1,0xffffff,"\xc5\x90\xc5\xb0\xc5\x91\xc5\xb1")||
       win_label(1,1,0,"\xc3")||!win_label(599,399,0,"X")||
       !win_label(1,21,0xffffff," / 5     LEFT  RIGHT      P PAUSE      R RESET      ESC EXIT"))
        return 111;
    int accent=0,help=0;
    for(int y=0;y<45;y++) for(int x=0;x<600;x++){
        if(win_pixel(x,y)==RGB(16,32,48)) continue;
        if(y<21&&x<70) accent++;
        if(y>=21) help++;
        if(x>=570) return 112;
    }
    if(!accent||!help||win_pixel(0,0)!=RGB(16,32,48)) return 113;
    if(!win_glyph(20,22,0xffffff,0x151)||!win_glyph(45,22,0xffffff,0x1f603)||
       win_glyph(1,1,0,0xd800)||win_glyph(1,1,0,0x110000)||win_glyph(1,1,0,-1)) return 93;
    puts("Labels: Hungarian, extreme camera, clipping and Star Catcher help OK");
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
    if(win_frame()!=0||win_frame()!=0||win_down('W')||win_mouse_x()!=-1||
       win_button(1)||win_toggle_fullscreen()||win_mouse_capture(true)) return 8;
    printf("Engine2D: 12 keys, focus loss, clipping bounds, close and delayed dt (%d ms) OK\n",dt);
    return 0;
}
