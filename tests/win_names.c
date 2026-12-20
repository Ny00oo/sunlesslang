// Exercise the Windows component policy on hosts without the Windows SDK.
#include "winname.h"
#include <stdio.h>
int main(void){
    const wchar_t *invalid[]={
        L"",L".",L"..",L"../x",L"C:x",L"\\\\host",L"x:y",L"a/b",L"x\\y",
        L"a ",L"b.",L"nUl",L"PrN.txt",L"aUX.",L"CON .slb",L"conIn$",L"CONOUT$.dat",
        L"LPT1.exe",L"CoM9",L"Lpt\u00b2.dat",L"COM\u00b9",L"lpt\u00b3",L"x?",L"x\n"
    };
    const wchar_t *valid[]={L"input",L"driver.slb",L".tmp",L"x..y",L"com10",
                            L"auxiliary",L"t\u00fck\u00f6r \U0001f319"};
    for(size_t i=0;i<sizeof invalid/sizeof *invalid;i++)
        if(component(invalid[i])) return 1;
    for(size_t i=0;i<sizeof valid/sizeof *valid;i++)
        if(!component(valid[i])) return 2;
    wchar_t boundary[257]={0};
    for(size_t i=0;i<256;i++) boundary[i]=L'x';
    if(component(boundary)) return 3;
    boundary[255]=0;
    if(!component(boundary)) return 4;
    puts("Windows component policy OK");
    return 0;
}
