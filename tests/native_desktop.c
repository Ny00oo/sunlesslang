#include <assert.h>
#include <stdio.h>
#include "../native/wm.h"

static void mouse(WMRequest *q,int x,int y,int press,int release){
    q->event=(InputEvent){.kind=POINTER,.pressed=press,.released=release};
    q->x=x;q->y=y;
    wm_step(q);
    assert(wm_valid(&q->state));
}
static void click(WMRequest *q,int x,int y){
    mouse(q,x,y,1,0);mouse(q,x,y,0,1);
}
static void key(WMRequest *q,int k){
    q->event=(InputEvent){.kind=DOWN,.key=k};
    wm_step(q);
    assert(wm_valid(&q->state));
}
static U32 random_word(void){
    static U32 n=17;
    n=1664525u*n+1013904223u;
    return n;
}
static void shell_test(void){
    WMRequest q={0};
    Workspace *w=&q.state;
    click(&q,8,290);
    assert(w->menu);
    click(&q,45,MENU_Y+ROW_Y+3*ROW_H+5);
    assert(!w->menu && wm_active(w)==3 && w->count==1);
    key(&q,KEY_ENTER);
    key(&q,59);key(&q,0xc8);key(&q,KEY_ENTER);
    assert(w->count==1 && w->panes[3].changes==1);
    key(&q,59);
    click(&q,240,92);
    assert(!w->menu && w->panes[3].changes==1);
    click(&q,62,282);
    assert(wm_active(w)==0);
    key(&q,61);
    click(&q,340,9);
    assert(w->restore==8 && wm_active(w)<0);
    key(&q,65);
    assert(!w->restore && wm_active(w)==3 && w->panes[0].hidden);
    key(&q,59);key(&q,KEY_ESC);
    assert(!w->menu);
    w->selection=WM_CAP;
    assert(!wm_valid(w));
    w->selection=0;w->restore=8;
    assert(!wm_valid(w));
}
static void arrow_settings(void){
    WMRequest q={0};
    assert(wm_open(&q.state)==0);
    Pane *p=q.state.panes;
    q.step=1;
    key(&q,KEY_RIGHT);
    assert(p->rect.x==22);
    q.step=2;q.shift=1;
    key(&q,0xd0);
    assert(p->rect.h==153);
    q.step=99;q.shift=0;
    key(&q,KEY_LEFT);
    assert(p->rect.x==14);
}
int main(void){
    shell_test();
    arrow_settings();
    WMRequest q={0};
    Workspace *w=&q.state;
    assert(wm_active(w)==-1 && wm_valid(w));
    for(int i=0;i<4;i++) assert(wm_open(w)==i);
    assert(wm_open(w)==-1);
    U32 old=w->panes[3].generation;
    assert(wm_close(w,3,old) && wm_open(w)==3 && !wm_close(w,3,old));
    assert(wm_close(w,3,old+1));
    w->panes[3].generation=UINT32_MAX;
    assert(wm_open(w)==-1);
    key(&q,63);
    assert(wm_hit(w,190,144)==1);
    click(&q,34,81);
    assert(wm_active(w)==0 && wm_hit(w,190,144)==0 && w->panes[0].changes==1);
    /* Press close, release outside. */
    mouse(&q,194,44,1,0);mouse(&q,250,42,0,1);
    assert(w->count==2);
    mouse(&q,42,45,1,0);mouse(&q,399,299,0,0);
    assert(w->panes[0].rect.x==215 && w->panes[0].rect.y==135);
    key(&q,KEY_ESC);
    assert(w->panes[0].rect.x==18 && w->panes[0].rect.y==39);
    mouse(&q,201,174,1,0);mouse(&q,0,0,0,0);
    assert(w->panes[0].rect.w==WM_MIN_W && w->panes[0].rect.h==WM_MIN_H);
    q.event=(InputEvent){.kind=RESET};
    wm_step(&q);
    assert(!w->grab && w->panes[0].rect.w==185);
    click(&q,177,48);
    assert(w->panes[0].full);
    click(&q,359,30);
    assert(w->panes[0].hidden && wm_active(w)==1);
    click(&q,63,282);
    assert(wm_active(w)==0 && w->panes[0].full);
    click(&q,376,29);
    assert(!w->panes[0].full && w->panes[0].rect.w==185);
    q.shift=1;key(&q,KEY_RIGHT);
    assert(w->panes[0].rect.w==193);
    q.shift=0;q.alt=1;key(&q,62);
    assert(wm_active(w)==1);
    click(&q,370,120);
    assert(wm_active(w)==-1);
    click(&q,8,290);
    assert(w->menu);
    key(&q,KEY_ENTER);
    assert(wm_active(w)==0 && !w->panes[0].changes);
    Workspace bad=*w;
    bad.order[0]=-1;
    assert(!wm_valid(&bad));
    bad=*w;bad.panes[0].rect.x=INT32_MAX;
    assert(!wm_valid(&bad));
    bad=*w;bad.order[1]=bad.order[0];bad.count++;
    assert(!wm_valid(&bad));
    w->panes[3].generation=0;
    for(unsigned i=0;i<100000;i++){
        static const int actions[]={59,65,0xc8,0xd0,60,61,62,63,KEY_ESC,KEY_LEFT,KEY_RIGHT,KEY_TAB,KEY_ENTER};
        U32 r=random_word();
        q.alt=(r>>10)&1;q.shift=(r>>11)&1;
        if(r&1) key(&q,actions[(r>>4)%13]);
        else mouse(&q,(r>>6)%400,(r>>13)%300,(r>>1)&1,(r>>2)&1);
        assert(wm_valid(w));
    }
    puts("Desktop focus, geometry, capture, stale handles and 100000 transitions OK");
}
