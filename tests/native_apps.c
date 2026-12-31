#define DESKTOP_WM
#include <assert.h>
#include <stdio.h>
#include "../native/apps.h"
#include "../native/app_pixels.h"

int main(void){
    Scheduler s={0};
    Workspace w={0};
    AppState a[WM_CAP]={0};
    static U32 buf[APP_PAGES*PAGE/4+1];
    for(unsigned i=0;i<WM_CAP;i++){
        assert(wm_open(&w)==(int)i);
        assert(reserve_task(&s,i+1,0,APP_BUDGET,50));
        a[i].generation=w.panes[i].generation;
    }
    assert(wm_open(&w)<0);
    for(unsigned i=0;i<WM_CAP;i++){
        Task *t=s.tasks+i+1;
        Pane *p=w.panes+i;
        assert(pick(&s,1)==(int)i+1);
        t->cpu.di=token(t,i+1);
        AppFrame f=app_request(a+i,p,i,t->cpu.di);
        assert(f.render && !app_accept(a+i,&f,p,i,t));
        f.sequence++;
#define REJECT(field) do { AppFrame bad=f; bad.field++; assert(!app_accept(a+i,&bad,p,i,t)); } while(0)
        REJECT(width); REJECT(height); REJECT(generation); REJECT(id);
        REJECT(sequence); REJECT(handle); REJECT(change);
#undef REJECT
        assert(app_accept(a+i,&f,p,i,t) && !app_accept(a+i,&f,p,i,t));
        assert(!app_request(a+i,p,i,t->cpu.di).render);
        p->full=1;
        f=app_request(a+i,p,i,t->cpu.di);
        assert(f.render && f.width*f.height<=APP_PAGES*PAGE/4);
        buf[f.width*f.height]=12345;
        app_pixels(buf,f.width,f.width,f.height,i,UINT32_MAX);
        assert(buf[f.width*f.height]==12345);
        f.sequence++;
        p->hidden=1;
        assert(!app_accept(a+i,&f,p,i,t));
        p->hidden=0;
        t->state=DEAD;
        release_task(&s,i+1);
        assert(reserve_task(&s,i+1,2,APP_BUDGET,50));
        t->cpu.di=token(t,i+1);
        assert(!app_accept(a+i,&f,p,i,t));
        t->state=DEAD;
        release_task(&s,i+1);
    }
    assert(!s.pages);
    puts("Desktop application protocol OK");
}
