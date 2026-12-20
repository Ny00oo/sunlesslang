#ifndef SUNLESS_WINNAME_H
#define SUNLESS_WINNAME_H
#include <stdbool.h>
#include <wchar.h>

// Reject Win32 aliases as well as native namespace and stream syntax.
// Components are passed to NT one at a time, never as an absolute string.
static bool component(const wchar_t *s){
    size_t n=wcslen(s);
    if(!n||n>255||s[n-1]==L'.'||s[n-1]==L' ') return false;
    if(wcspbrk(s,L"\\/:*?\"<>|")) return false;
    for(size_t i=0;i<n;i++) if(s[i]<32||s[i]==127) return false;
    size_t stem=wcscspn(s,L".");
    while(stem&&s[stem-1]==L' ') stem--;
    if(stem<=7){
        wchar_t key[8]={0};
        for(size_t i=0;i<stem;i++)
            key[i]=(s[i]>=L'a'&&s[i]<=L'z')?s[i]-32:s[i];
        if(!wcscmp(key,L"CON")||!wcscmp(key,L"PRN")||!wcscmp(key,L"AUX")||
           !wcscmp(key,L"NUL")||!wcscmp(key,L"CONIN$")||!wcscmp(key,L"CONOUT$")) return false;
        if(stem==4&&(!wcsncmp(key,L"COM",3)||!wcsncmp(key,L"LPT",3))&&
           wcschr(L"0123456789\u00b9\u00b2\u00b3",key[3])) return false;
    }
    return true;
}

#endif
