// Exercise the real launcher with synthetic XInput events and monitor sizes.
#define UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <assert.h>
static HWND foreground;
static UINT pressed;
static RECT client;
static LRESULT dispatch(HWND h,UINT msg,WPARAM key,LPARAM lp){
    (void)h;(void)lp;
    assert(msg==WM_KEYDOWN&&!pressed);
    pressed=(UINT)key;
    return 0;
}
#define GetForegroundWindow() foreground
#define SendMessageW dispatch
#define GetClientRect(h,r) ((void)(h),*(r)=client)
#include "../tools/launcher/sunlessapps_win.c"

static XINPUT_STATE input;
static DWORD WINAPI sample(DWORD index,XINPUT_STATE *state){
    if(index!=2) return ERROR_DEVICE_NOT_CONNECTED;
    *state=input;
    return ERROR_SUCCESS;
}
static void expect(HWND h,WORD keys,SHORT axis,UINT expected){
    input.Gamepad.wButtons=keys;
    input.Gamepad.sThumbLY=axis;
    pressed=0;
    controller(h);
    assert(pressed==expected);
}
int main(void){
    HWND h=(HWND)(UINT_PTR)1;
    readPad=sample;
    fullscreen=true;
    expect(h,XINPUT_GAMEPAD_A,0,0);
    foreground=h;
    expect(h,XINPUT_GAMEPAD_A,0,0);
    expect(h,0,0,0);
    expect(h,XINPUT_GAMEPAD_A,0,VK_RETURN);
    expect(h,XINPUT_GAMEPAD_A,0,0);
    expect(h,XINPUT_GAMEPAD_DPAD_UP,0,VK_UP);
    expect(h,XINPUT_GAMEPAD_DPAD_DOWN,0,VK_DOWN);
    expect(h,0,2000,0);
    expect(h,0,24000,VK_UP);
    expect(h,0,-24000,VK_DOWN);
    expect(h,XINPUT_GAMEPAD_START,0,VK_F2);
    expect(h,XINPUT_GAMEPAD_X,0,'C');
    expect(h,XINPUT_GAMEPAD_Y,0,'R');
    expect(h,XINPUT_GAMEPAD_B,0,VK_ESCAPE);
    child=(HANDLE)h;
    expect(h,XINPUT_GAMEPAD_A,0,0);
    child=NULL;
    expect(h,XINPUT_GAMEPAD_A,0,0);
    fullscreen=false;
    expect(h,XINPUT_GAMEPAD_B,0,0);
    const RECT sizes[]={{0,0,840,560},{0,0,3840,2160},{0,0,900,1600},
                        {0,0,3440,1440},{0,0,640,480},{0,0,1366,768}};
    for(unsigned i=0;i<sizeof sizes/sizeof *sizes;i++){
        client=sizes[i];
        View v=viewport(h);
        assert(v.x>=0&&v.y>=0&&v.w>0&&v.h>0);
        assert(v.x+v.w<=client.right&&v.y+v.h<=client.bottom);
        assert(v.w==client.right||v.h==client.bottom);
        for(int j=0;j<4;j++){
            RECT r=button(j,v.logical);
            assert(r.left>=0&&r.right<=v.logical&&r.left<r.right);
            if(j) assert(button(j-1,v.logical).right<r.left);
        }
    }
    puts("Console input and viewport OK");
    return 0;
}
