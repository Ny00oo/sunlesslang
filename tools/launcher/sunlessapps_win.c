// Sunless Apps. No shell, no application-provided command lines or grants.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <stdlib.h>
#include <stdio.h>
#include "winname.h"

#define TITLE L"SUNLESS APPS LAUNCHER"
enum { W=840,H=560,ROWS=7,TOP=109,ROW=47 };
static const COLORREF ink=RGB(9,17,28),panel=RGB(17,31,46),mint=RGB(67,235,203),
    white=RGB(233,244,251),muted=RGB(151,177,197),alert=RGB(255,154,132);
typedef struct {wchar_t file[256],title[256],description[512];} App;
static App *apps;
static int count,selected;
static HFONT body,bold,heading;
static HANDLE child,reader;
static bool checking,failed;
static char output[8192];
static DWORD used;
static wchar_t status[8192],exe[32768];
static const RECT buttons[]={{24,476,240,532},{252,476,428,532},{440,476,632,532},{644,476,816,532}};
static const wchar_t *labels[]={L"Run App   /   Enter",L"Check   /   C",L"Refresh   /   R",L"Exit   /   Esc"};

static void report(HWND h,const wchar_t *state,const wchar_t *detail,bool error){
    wchar_t caption[128];
    swprintf(caption,128,TITLE L"  |  %ls",state);
    SetWindowTextW(h,caption);
    swprintf(status,8192,L"%.36ls   %.8100ls",state,detail);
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
    if(code) report(h,L"Error",*detail?detail:L"See error/log_YYYY-MM-DD.log for details.",true);
    else report(h,checking?L"Check passed":L"Finished",apps[selected].file,false);
}

static void launch(HWND h,bool check){
    if(child||!count) return;
    wchar_t path[280],cmd[512];
    swprintf(path,280,L"sunapps\\%ls",apps[selected].file);
    if(!regular(L"sunapps",true)||!regular(path,false)||!regular(exe,false)){
        report(h,L"Error",L"Missing or unsafe app or sunless.exe. Press R to refresh.",true);
        return;
    }
    swprintf(cmd,512,L"sunless.exe %ls \"%ls\"",check?L"check":
             L"--steps 0 --allow console.write --allow-read sunapps run",path);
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
    if(ok) ok=CreateProcessW(exe,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi);
    if(writer) CloseHandle(writer);
    if(nul!=INVALID_HANDLE_VALUE) CloseHandle(nul);
    if(!ok){
        KillTimer(h,1);
        if(reader) CloseHandle(reader);
        reader=NULL;
        report(h,L"Error",L"Cannot start sunless.exe.",true);
        return;
    }
    CloseHandle(pi.hThread);
    child=pi.hProcess;used=0;checking=check;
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
static void paint(HWND h){
    PAINTSTRUCT ps;
    HDC screen=BeginPaint(h,&ps),dc=CreateCompatibleDC(screen);
    HBITMAP image=CreateCompatibleBitmap(screen,W,H);
    HGDIOBJ old=SelectObject(dc,image);
    SetBkMode(dc,TRANSPARENT);
    UINT line=DT_SINGLELINE|DT_VCENTER;
    box(dc,(RECT){0,0,W,H},mint);
    box(dc,(RECT){2,2,W-2,H-2},ink);
    label(dc,(RECT){24,15,700,58},heading,mint,TITLE,line);
    label(dc,(RECT){25,57,815,91},body,muted,L"LOCAL LIBRARY     /     Up & Down to browse     /     1-9 or double-click to run",line);
    wchar_t num[64];
    swprintf(num,64,L"%d / %d",count?selected+1:0,count);
    label(dc,(RECT){630,16,812,58},bold,white,num,line|DT_RIGHT);
    int start=selected/ROWS*ROWS;
    for(int i=start;i<count&&i<start+ROWS;i++){
        int y=TOP+(i-start)*ROW;
        box(dc,(RECT){24,y,422,y+43},i==selected?RGB(24,68,76):panel);
        if(i==selected) box(dc,(RECT){24,y,28,y+43},mint);
        swprintf(num,64,L"%02d",i+1);
        label(dc,(RECT){40,y,82,y+43},body,mint,num,line);
        label(dc,(RECT){86,y,407,y+43},bold,white,apps[i].title,line);
    }
    box(dc,(RECT){440,TOP,816,434},panel);
    if(count){
        App *a=apps+selected;
        label(dc,(RECT){460,124,798,162},bold,mint,a->title,line);
        label(dc,(RECT){460,164,798,194},body,muted,a->file,line);
        label(dc,(RECT){460,206,798,289},body,white,a->description,DT_WORDBREAK);
    }
    box(dc,(RECT){460,298,796,299},muted);
    label(dc,(RECT){460,312,798,425},body,failed?alert:mint,status,DT_WORDBREAK);
    for(int i=0;i<4;i++){
        box(dc,buttons[i],i?panel:mint);
        label(dc,buttons[i],bold,i?white:ink,labels[i],line|DT_CENTER);
    }
    BitBlt(screen,0,0,W,H,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);EndPaint(h,&ps);
}

static LRESULT CALLBACK window(HWND h,UINT msg,WPARAM key,LPARAM lp){
    switch(msg){
    case WM_PAINT:paint(h);return 0;
    case WM_TIMER:poll(h);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        for(int i=0;i<4;i++) if(PtInRect(buttons+i,p)){
            static const int keys[]={VK_RETURN,'C','R',VK_ESCAPE};
            return SendMessageW(h,WM_KEYDOWN,keys[i],0);
        }
        int index=selected/ROWS*ROWS+(p.y-TOP)/ROW;
        if(!child&&p.x>=24&&p.x<422&&p.y>=TOP&&p.y<TOP+ROWS*ROW&&index<count){
            selected=index;
            report(h,L"Selected",apps[index].file,false);
            if(msg==WM_LBUTTONDBLCLK) launch(h,false);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if(key==VK_ESCAPE){DestroyWindow(h);return 0;}
        if(child) return 0;
        if(key==VK_UP||key==VK_DOWN){
            if(count){
                selected=(selected+(key==VK_UP?count-1:1))%count;
                report(h,L"Selected",apps[selected].file,false);
            }
        }else if(lp&(1L<<30)) return 0;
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
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
    RECT r={0,0,W,H};
    AdjustWindowRect(&r,style,FALSE);
    body=font(17,400);bold=font(18,600);heading=font(28,700);
    HWND h=CreateWindowW(wc.lpszClassName,TITLE,style,CW_USEDEFAULT,CW_USEDEFAULT,
                         r.right-r.left,r.bottom-r.top,NULL,NULL,instance,NULL);
    if(!h) return 1;
    refresh(h);ShowWindow(h,show);
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    if(child){CloseHandle(child);CloseHandle(reader);}
    DeleteObject(body);DeleteObject(bold);DeleteObject(heading);free(apps);
    return 0;
}
