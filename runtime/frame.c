#include "frame.h"

bool frame_start(FrameClock *s,const FrameHost *h,int64_t hz){
    int64_t first;
    if(hz<60||!h->clock(h->context,&first)||first<0) return false;
    *s=(FrameClock){hz,first,first,0};
    return true;
}

int frame_next(FrameClock *s,const FrameHost *h,FrameView view){
    if(!view.pixels||view.width<1||view.height<1||view.stride<view.width) return -1;
    const int64_t hz=s->hz,period=hz/60;
    if(!period||s->deadline>INT64_MAX-period) return -1;
    const int64_t target=s->deadline+period;
    int64_t now,last=s->previous;
    for(;;){
        if(!h->clock(h->context,&now)||now<last) return -1;
        if(now>=target) break;
        if(!h->wait(h->context,target-now,hz)) return -1;
        last=now;
    }
    if(!h->pump(h->context)) return 0;
    if(!h->present(h->context,view)||!h->clock(h->context,&last)||last<now) return -1;

    // Include drawing and presentation. Skip missed deadlines after a stall.
    int64_t ticks=last-s->previous;
    if(ticks/hz>2147482||ticks>(INT64_MAX-s->carry)/1000) return -1;
    int64_t scaled=ticks*1000+s->carry;
    s->carry=scaled%hz;
    s->previous=last;
    s->deadline=last-target>=period?last:target;
    int dt=(int)(scaled/hz);
    return dt>0?dt:1;
}
