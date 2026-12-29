// Sunless Apps. No shell, no application-provided command lines or grants.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <xinput.h>
#include <stdlib.h>
#include <stdio.h>
#include "winname.h"

#define TITLE L"SUNLESS APPS LAUNCHER"
enum { W=840,H=560,ROWS=6,TOP=109,ROW=47 };
static const COLORREF ink=RGB(9,17,28),panel=RGB(17,31,46),mint=RGB(67,235,203),
    white=RGB(233,244,251),muted=RGB(151,177,197),alert=RGB(255,154,132);
typedef struct {wchar_t file[256],title[256],description[512];} App;
static App *apps;
static int count,selected;
static HFONT body,bold,heading;
static HANDLE child,reader;
static bool checking,failed,managing;
static const RECT libraryButton={24,392,422,435};
static char output[8192];
static DWORD used;
static wchar_t status[8192],consoleStatus[8192],exe[32768];
static const RECT buttons[]={{24,476,240,532},{252,476,428,532},{440,476,632,532},{644,476,816,532}};
static const wchar_t *labels[]={L"Run App   /   Enter",L"Check   /   C",L"Refresh   /   R",L"Exit   /   Esc"};

static bool fullscreen;
static RECT restored;
static const DWORD normalStyle=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
static RECT monitor(HWND h){
    MONITORINFO m={0};
    m.cbSize=sizeof m;
    GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&m);
    return m.rcMonitor;
}

static void toggle(HWND h){
    RECT before,target;
    if(!GetWindowRect(h,&before)) return;
    if(!fullscreen) restored=before;
    target=fullscreen?restored:monitor(h);
    if(IsRectEmpty(&target)) return;
    LONG_PTR style=GetWindowLongPtrW(h,GWL_STYLE);
    LONG_PTR next=(style&~(WS_POPUP|normalStyle))|(fullscreen?normalStyle:WS_POPUP);
    if(!SetWindowLongPtrW(h,GWL_STYLE,next)) return;
    fullscreen=!fullscreen;
    if(!SetWindowPos(h,NULL,target.left,target.top,target.right-target.left,target.bottom-target.top,
                     SWP_FRAMECHANGED|SWP_NOZORDER|SWP_NOACTIVATE)){
        fullscreen=!fullscreen;
        SetWindowLongPtrW(h,GWL_STYLE,style);
    }
    InvalidateRect(h,NULL,FALSE);
}

// One transform for drawing and hit testing, including portrait and ultrawide displays.
typedef struct {int x,y,w,h,logical;} View;
static View viewport(HWND h){
    RECT r;
    GetClientRect(h,&r);
    int w=max(1,r.right),height=max(1,r.bottom);
    int logical=max(W,min(1200,MulDiv(w,H,height)));
    int width=max(1,min(w,MulDiv(height,logical,H)));
    int pixels=max(1,min(height,MulDiv(w,H,logical)));
    return (View){(w-width)/2,(height-pixels)/2,width,pixels,logical};
}

static RECT button(int i,int width){
    RECT r=buttons[i];
    r.left+=i*(width-W)/4;
    r.right+=(i+1)*(width-W)/4;
    return r;
}

typedef DWORD (WINAPI *ReadPad)(DWORD,XINPUT_STATE *);
static ReadPad readPad;
static void controller(HWND h){
    static WORD held[4];
    static bool active;
    bool enabled=fullscreen&&!child&&GetForegroundWindow()==h;
    if(!enabled){active=false;return;}
    UINT action=0;
    for(DWORD i=0;i<4;i++){
        XINPUT_STATE s;
        if(readPad(i,&s)!=ERROR_SUCCESS){held[i]=0;continue;}
        WORD down=s.Gamepad.wButtons;
        if(s.Gamepad.sThumbLY>18000) down|=XINPUT_GAMEPAD_DPAD_UP;
        if(s.Gamepad.sThumbLY< -18000) down|=XINPUT_GAMEPAD_DPAD_DOWN;
        WORD edge=down&~held[i];
        held[i]=down;
        if(action||!active) continue;
        if(edge&XINPUT_GAMEPAD_DPAD_UP) action=VK_UP;
        else if(edge&XINPUT_GAMEPAD_DPAD_DOWN) action=VK_DOWN;
        else if(edge&XINPUT_GAMEPAD_START) action=VK_F2;
        else if(edge&XINPUT_GAMEPAD_A) action=VK_RETURN;
        else if(edge&XINPUT_GAMEPAD_X) action='C';
        else if(edge&XINPUT_GAMEPAD_Y) action='R';
        else if(edge&XINPUT_GAMEPAD_B) action=VK_ESCAPE;
    }
    active=true;
    if(action) SendMessageW(h,WM_KEYDOWN,action,0);
}

static void report(HWND h,const wchar_t *state,const wchar_t *detail,bool error){
    wchar_t caption[128];
    swprintf(caption,128,TITLE L"  |  %ls",state);
    SetWindowTextW(h,caption);
    swprintf(status,8192,L"%.36ls   %.8100ls",state,detail);
    wcscpy(consoleStatus,status);
    if(!wcscmp(state,L"Ready")) wcscpy(consoleStatus,L"Helyi játékok  /  Csak olvasás a sunapps mappából és konzolkimenet.");
    else if(!wcscmp(state,L"Missing folder")) wcscpy(consoleStatus,L"Hiányzik a sunapps mappa. Hozd létre az indító mellett, majd frissíts.");
    else if(!error){
        const wchar_t *prefix=!wcscmp(state,L"Running")?L"Játék fut":
            !wcscmp(state,L"Checking")?L"Ellenőrzés folyamatban":
            !wcscmp(state,L"Check passed")?L"Sikeres ellenőrzés":
            !wcscmp(state,L"Finished")?L"Játék vége":L"Kiválasztva";
        swprintf(consoleStatus,8192,L"%ls   /   %.8100ls",prefix,detail);
    }
    failed=error;
    InvalidateRect(h,NULL,FALSE);
}

static bool regular(const wchar_t *path,bool directory){
    DWORD a=GetFileAttributesW(path);
    return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_REPARSE_POINT)&&
           !!(a&FILE_ATTRIBUTE_DIRECTORY)==directory;
}

static void metadata(App *a){
    wchar_t path[280];
    swprintf(path,280,L"sunapps\\%ls",a->file);
    wcscpy(a->title,a->file);
    a->title[wcslen(a->title)-4]=0;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(f==INVALID_HANDLE_VALUE) return;
    char data[4097];
    DWORD n=0;
    BOOL ok=ReadFile(f,data,sizeof data-1,&n,NULL);
    CloseHandle(f);
    if(!ok) return;
    data[n]=0;
    char *p=data+(strncmp(data,"\xef\xbb\xbf",3)?0:3);
    while(*p){
        p+=strspn(p," \t\r\n");
        if(*p=='#') p++;
        else if(!strncmp(p,"//",2)) p+=2;
        else break;
        p+=strspn(p," \t");
        char *end=p+strcspn(p,"\r\n");
        if(*end) *end++=0;
        bool title=!strncmp(p,"Title:",6);
        if(title||!strncmp(p,"Description:",12)){
            p+=title?6:12;
            p+=strspn(p," \t");
            wchar_t line[4097];
            if(*p&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p,-1,line,4097))
                lstrcpynW(title?a->title:a->description,line,title?256:512);
        }
        p=end;
    }
}

static int order(const void *a,const void *b){
    return wcscmp(((const App *)a)->file,((const App *)b)->file);
}

static void refresh(HWND h){
    if(child) return;
    free(apps);apps=NULL;count=selected=0;
    WIN32_FIND_DATAW f;
    if(!regular(L"sunapps",true)){
        report(h,L"Missing folder",L"Create sunapps next to sunlessapps.exe and press R.",true);
        return;
    }
    HANDLE scan=FindFirstFileW(L"sunapps\\*.sun",&f);
    DWORD result=GetLastError();
    if(scan!=INVALID_HANDLE_VALUE){
        do{
            size_t n=wcslen(f.cFileName);
            if(n<=4||_wcsicmp(f.cFileName+n-4,L".sun")||!component(f.cFileName)||
               (f.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))) continue;
            if(count%32==0){
                App *more=realloc(apps,((size_t)count+32)*sizeof(App));
                if(!more){FindClose(scan);report(h,L"Error",L"Out of memory.",true);return;}
                apps=more;
            }
            App *a=apps+count++;
            *a=(App){0};
            wcscpy(a->file,f.cFileName);
            metadata(a);
        }while(FindNextFileW(scan,&f));
        result=GetLastError();
        FindClose(scan);
    }
    if(count) qsort(apps,count,sizeof(App),order);
    if(result!=ERROR_NO_MORE_FILES&&result!=ERROR_FILE_NOT_FOUND)
        report(h,L"Error",L"Cannot enumerate sunapps.",true);
    else report(h,L"Ready",count?L"Run trusted apps only. Access: console.write and read-only sunapps.":L"Add a .sun file to sunapps and press R.",false);
}

// Poll the diagnostic pipe without blocking the message loop. Even after the
// display cap is reached, drain the stream so a verbose child can finish.
static void poll(HWND h){
    if(!child) return;
    bool done=WaitForSingleObject(child,0)==WAIT_OBJECT_0;
    DWORD available,got;
    char block[4096];
    for(int i=0;i<32&&PeekNamedPipe(reader,NULL,0,NULL,&available,NULL)&&available;i++){
        if(!ReadFile(reader,block,min(available,sizeof block),&got,NULL)||!got) break;
        DWORD keep=min(got,sizeof output-used-1);
        memcpy(output+used,block,keep);
        used+=keep;
    }
    if(!done) return;
    DWORD code=1;
    GetExitCodeProcess(child,&code);
    CloseHandle(child);CloseHandle(reader);child=reader=NULL;
    KillTimer(h,1);
    output[used]=0;
    wchar_t detail[8192]={0};
    MultiByteToWideChar(CP_UTF8,0,output,-1,detail,8192);
    if(fullscreen&&!checking&&!IsIconic(h)) SetForegroundWindow(h);
    if(code) report(h,L"Error",*detail?detail:L"See error/log_YYYY-MM-DD.log for details.",true);
    else if(managing) refresh(h);
    else report(h,checking?L"Check passed":L"Finished",apps[selected].file,false);
}

static void start(HWND h,bool check,bool manager,const wchar_t *program,wchar_t *cmd,const wchar_t *path);

// Check on each action, including already-open windows and numeric shortcuts.
static bool protected_store(void){
    wchar_t path[32768];
    DWORD size=GetEnvironmentVariableW(L"USERPROFILE",path,32768);
    if(!size||size>32600) return true;
    wcscat(path,L"\\.sunless\\apps\\family");
    if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES) return true;
    DWORD error=GetLastError();
    return error!=ERROR_FILE_NOT_FOUND&&error!=ERROR_PATH_NOT_FOUND;
}

static void launch(HWND h,bool check){
    if(child||!count) return;
    if(protected_store()){
        report(h,L"Error",L"Családi mód aktív. Nyisd meg a Telepített játékokat (F2).",true);
        return;
    }
    wchar_t path[280],cmd[512];
    swprintf(path,280,L"sunapps\\%ls",apps[selected].file);
    if(!regular(L"sunapps",true)||!regular(path,false)||!regular(exe,false)){
        report(h,L"Error",L"Missing or unsafe app or sunless.exe. Press R to refresh.",true);
        return;
    }
    swprintf(cmd,512,L"sunless.exe %ls \"%ls\"",check?L"check":
             L"--steps 0 --allow console.write --allow-read sunapps run",path);
    start(h,check,false,exe,cmd,path);
}

static void library(HWND h){
    if(child) return;
    wchar_t python[32768],local[32768];
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",local,32768);
    if(!n||n>32600) local[0]=0;
    swprintf(python,32768,L"%ls\\Programs\\Python\\Launcher\\py.exe",local);
    if(!local[0]||!regular(python,false)){
        n=GetWindowsDirectoryW(local,32768);
        if(!n||n>32600) local[0]=0;
        swprintf(python,32768,L"%ls\\py.exe",local);
    }
    if(!local[0]||!regular(python,false)||!regular(L"tools",true)||
       !regular(L"tools\\console_library.py",false)){
        report(h,L"Error",L"Python 3.9+ (py.exe), Tk és a teljes Sunless csomag szükséges.",true);
        return;
    }
    wchar_t cmd[]=L"py.exe -3 -I -S -B -X utf8 tools\\console_library.py";
    start(h,false,true,python,cmd,L"Telepített játékok");
}

static void start(HWND h,bool check,bool manager,const wchar_t *program,wchar_t *cmd,const wchar_t *path){
    SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};
    HANDLE writer=NULL;
    HANDLE nul=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                           &sa,OPEN_EXISTING,0,NULL);
    STARTUPINFOW si={0};
    PROCESS_INFORMATION pi={0};
    si.cb=sizeof si;si.dwFlags=STARTF_USESTDHANDLES;
    si.hStdInput=si.hStdOutput=nul;
    bool ok=nul!=INVALID_HANDLE_VALUE&&CreatePipe(&reader,&writer,&sa,0)&&
            SetHandleInformation(reader,HANDLE_FLAG_INHERIT,0)&&SetTimer(h,1,40,NULL);
    si.hStdError=writer;
    if(ok) ok=CreateProcessW(program,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi);
    if(writer) CloseHandle(writer);
    if(nul!=INVALID_HANDLE_VALUE) CloseHandle(nul);
    if(!ok){
        KillTimer(h,1);
        if(reader) CloseHandle(reader);
        reader=NULL;
        report(h,L"Error",manager?L"Python launcher unavailable.":L"Cannot start sunless.exe.",true);
        return;
    }
    CloseHandle(pi.hThread);
    child=pi.hProcess;used=0;checking=check;managing=manager;
    report(h,check?L"Checking":L"Running",path,false);
}

static void box(HDC dc,RECT r,COLORREF color){
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,GetStockObject(DC_BRUSH));
}
static void label(HDC dc,RECT r,HFONT font,COLORREF color,const wchar_t *s,UINT flags){
    SelectObject(dc,font);SetTextColor(dc,color);
    DrawTextW(dc,s,-1,&r,flags|DT_NOPREFIX|DT_END_ELLIPSIS);
}
// A deterministic dusk skyline for each entry, without opening any asset paths.
static void banner(HDC dc,int right,const wchar_t *file){
    unsigned seed=17;
    while(*file) seed=seed*31+*file++;
    COLORREF sky=RGB(32,43,82),sun=RGB(255,176,112);
    box(dc,(RECT){440,TOP,right,205},sky);
    for(int i=0;i<38;i++){
        seed=1664525u*seed+1013904223u;
        int x=446+(int)(seed%(right-455)),y=115+(int)((seed>>16)%58);
        box(dc,(RECT){x,y,x+2,y+2},muted);
    }
    HGDIOBJ pen=SelectObject(dc,GetStockObject(NULL_PEN));
    HGDIOBJ brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,sun);
    Ellipse(dc,right-112,122,right-42,192);
    for(int y=155;y<190;y+=6) box(dc,(RECT){right-113,y,right-41,y+2},sky);
    for(int layer=0;layer<2;layer++){
        SetDCBrushColor(dc,layer?RGB(20,36,55):RGB(58,72,110));
        for(int x=440;x<right;x+=52){
            int end=min(right,x+80);
            seed=1664525u*seed+1013904223u;
            POINT peak[]={{x,205},{(x+end)/2,145+layer*25+(int)(seed%28)},{end,205}};
            Polygon(dc,peak,3);
        }
    }
    SelectObject(dc,brush);SelectObject(dc,pen);
}

static void paint(HWND h){
    View v=viewport(h);
    int width=v.logical;
    PAINTSTRUCT ps;
    HDC screen=BeginPaint(h,&ps),dc=CreateCompatibleDC(screen);
    HBITMAP image=CreateCompatibleBitmap(screen,v.w,v.h);
    if(!dc||!image){
        if(dc) DeleteDC(dc);
        if(image) DeleteObject(image);
        EndPaint(h,&ps);
        return;
    }
    SetMapMode(dc,MM_ANISOTROPIC);
    SetWindowExtEx(dc,width,H,NULL);
    SetViewportExtEx(dc,v.w,v.h,NULL);
    HGDIOBJ old=SelectObject(dc,image);
    SetBkMode(dc,TRANSPARENT);
    UINT line=DT_SINGLELINE|DT_VCENTER;
    box(dc,(RECT){0,0,width,H},mint);
    box(dc,(RECT){2,2,width-2,H-2},ink);
    label(dc,(RECT){24,15,700,58},heading,mint,fullscreen?L"SUNLESS   /   Játéktár":TITLE,line);
    label(dc,(RECT){25,57,width-24,91},body,muted,fullscreen?
          L"Fel / le   ·   Iránygombok vagy bal kar     /     F11   Ablakos mód     /     Csak megbízható játékot indíts":
          L"LOCAL LIBRARY     /     Up & Down to browse     /     Double-click to run     /     F11 Full screen",line);
    wchar_t num[64];
    swprintf(num,64,L"%d / %d",count?selected+1:0,count);
    label(dc,(RECT){width-184,16,width-28,58},bold,white,num,line|DT_RIGHT);
    int start=selected/ROWS*ROWS;
    for(int i=start;i<count&&i<start+ROWS;i++){
        int y=TOP+(i-start)*ROW;
        box(dc,(RECT){24,y,422,y+43},i==selected?RGB(24,68,76):panel);
        if(i==selected) box(dc,(RECT){24,y,28,y+43},mint);
        swprintf(num,64,L"%02d",i+1);
        label(dc,(RECT){40,y,82,y+43},body,mint,num,line);
        label(dc,(RECT){86,y,407,y+43},bold,white,apps[i].title,line);
    }
    box(dc,libraryButton,RGB(34,58,87));
    label(dc,libraryButton,bold,mint,fullscreen?L"Telepített játékok   /   F2 · Start":L"Installed games   /   F2",line|DT_CENTER);
    if(!count) label(dc,(RECT){40,TOP,406,210},bold,muted,
        fullscreen?L"Nincs játék. Másolj .sun fájlt a sunapps mappába, majd frissíts.":L"No apps found.",DT_WORDBREAK);
    box(dc,(RECT){440,TOP,width-24,434},panel);
    if(fullscreen&&count&&!failed){
        App *a=apps+selected;
        banner(dc,width-24,a->file);
        label(dc,(RECT){460,209,width-44,250},heading,mint,a->title,line);
        label(dc,(RECT){460,250,width-44,275},body,muted,a->file,line);
        label(dc,(RECT){460,281,width-44,361},body,white,a->description,DT_WORDBREAK);
        box(dc,(RECT){460,366,width-44,367},muted);
        label(dc,(RECT){460,373,width-44,430},body,mint,consoleStatus,DT_WORDBREAK);
    }else{
        if(count){
            App *a=apps+selected;
            label(dc,(RECT){460,124,width-44,162},bold,mint,a->title,line);
            label(dc,(RECT){460,164,width-44,194},body,muted,a->file,line);
            label(dc,(RECT){460,206,width-44,289},body,white,a->description,DT_WORDBREAK);
        }
        box(dc,(RECT){460,298,width-44,299},muted);
        label(dc,(RECT){460,312,width-44,425},body,failed?alert:mint,fullscreen?consoleStatus:status,DT_WORDBREAK);
    }
    for(int i=0;i<4;i++){
        static const wchar_t *actions[]={L"Indítás   Enter / A",L"Ellenőrzés   C / X",L"Frissítés   R / Y",L"Kilépés   Esc / B"};
        RECT r=button(i,width);
        box(dc,r,i?panel:mint);
        label(dc,r,bold,i?white:ink,fullscreen?actions[i]:labels[i],line|DT_CENTER);
    }
    box(screen,ps.rcPaint,ink);
    SetMapMode(dc,MM_TEXT);
    BitBlt(screen,v.x,v.y,v.w,v.h,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);EndPaint(h,&ps);
}

static LRESULT CALLBACK window(HWND h,UINT msg,WPARAM key,LPARAM lp){
    switch(msg){
    case WM_PAINT:paint(h);return 0;
    case WM_TIMER:
        if(key==1) poll(h);
        else if(key==2&&readPad) controller(h);
        return 0;
    case WM_ERASEBKGND:return 1;
    case WM_DISPLAYCHANGE:
        if(fullscreen){
            RECT r=monitor(h);
            if(!IsRectEmpty(&r)) SetWindowPos(h,NULL,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
            InvalidateRect(h,NULL,FALSE);
        }
        return 0;
    case WM_MOUSEWHEEL:
        return SendMessageW(h,WM_KEYDOWN,GET_WHEEL_DELTA_WPARAM(key)>0?VK_UP:VK_DOWN,0);
    case WM_DESTROY:PostQuitMessage(0);return 0;
    case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        View v=viewport(h);
        if(p.x<v.x||p.y<v.y||p.x>=v.x+v.w||p.y>=v.y+v.h) return 0;
        p.x=(p.x-v.x)*v.logical/v.w;
        p.y=(p.y-v.y)*H/v.h;
        for(int i=0;i<4;i++){
            RECT r=button(i,v.logical);
            if(!PtInRect(&r,p)) continue;
            static const int keys[]={VK_RETURN,'C','R',VK_ESCAPE};
            return SendMessageW(h,WM_KEYDOWN,keys[i],0);
        }
        if(PtInRect(&libraryButton,p)){library(h);return 0;}
        int index=selected/ROWS*ROWS+(p.y-TOP)/ROW;
        if(!child&&p.x>=24&&p.x<422&&p.y>=TOP&&p.y<TOP+ROWS*ROW&&index<count){
            selected=index;
            report(h,L"Selected",apps[index].file,false);
            if(msg==WM_LBUTTONDBLCLK) launch(h,false);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if(key==VK_F11){
            if(!child&&!(lp&(1L<<30))) toggle(h);
            return 0;
        }
        if(key==VK_ESCAPE){DestroyWindow(h);return 0;}
        if(child) return 0;
        if(key==VK_UP||key==VK_DOWN){
            if(count){
                selected=(selected+(key==VK_UP?count-1:1))%count;
                report(h,L"Selected",apps[selected].file,false);
            }
        }else if(lp&(1L<<30)) return 0;
        else if(key==VK_F2) library(h);
        else if(key=='R') refresh(h);
        else if(key=='C'||key==VK_RETURN) launch(h,key=='C');
        else if(key>='1'&&key<='9'&&(int)key-'1'<count){
            selected=(int)key-'1';launch(h,false);
        }
        return 0;
    }
    return DefWindowProcW(h,msg,key,lp);
}

static HFONT font(int size,int weight){
    return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,
                       CLEARTYPE_QUALITY,0,L"Segoe UI");
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE previous,PWSTR args,int show){
    (void)previous;(void)args;
    SetProcessDPIAware();
    DWORD len=GetModuleFileNameW(NULL,exe,32768);
    if(!len||len>=32768) return 1;
    wchar_t *name=wcsrchr(exe,L'\\');
    if(!name||name-exe>32750) return 1;
    *++name=0;
    if(!SetCurrentDirectoryW(exe)) return 1;
    wcscpy(name,L"sunless.exe");
    WNDCLASSW wc={0};
    wc.style=CS_DBLCLKS;wc.lpfnWndProc=window;wc.hInstance=instance;
    wc.hCursor=LoadCursorW(NULL,IDC_ARROW);wc.lpszClassName=L"SunlessApps";
    if(!RegisterClassW(&wc)) return 1;
    DWORD style=normalStyle;
    RECT r={0,0,W,H};
    AdjustWindowRect(&r,style,FALSE);
    body=font(17,400);bold=font(18,600);heading=font(28,700);
    HWND h=CreateWindowW(wc.lpszClassName,TITLE,style,CW_USEDEFAULT,CW_USEDEFAULT,
                         r.right-r.left,r.bottom-r.top,NULL,NULL,instance,NULL);
    if(!h) return 1;
    HMODULE pad=LoadLibraryExW(L"xinput1_4.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!pad) pad=LoadLibraryExW(L"xinput9_1_0.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(pad){
        FARPROC fn=GetProcAddress(pad,"XInputGetState");
        memcpy(&readPad,&fn,sizeof readPad);
        if(readPad) SetTimer(h,2,60,NULL);
    }
#ifdef SUNLESS_CONSOLE_LAUNCHER
    toggle(h);
#else
    if(!wcscmp(args,L"--fullscreen")) toggle(h);
#endif
    refresh(h);ShowWindow(h,fullscreen?SW_SHOWNORMAL:show);
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    if(child){CloseHandle(child);CloseHandle(reader);}
    if(pad) FreeLibrary(pad);
    DeleteObject(body);DeleteObject(bold);DeleteObject(heading);free(apps);
    return 0;
}
