#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../native/scheduler.h"

static void timing(void){
    Scheduler s={0};
    for(unsigned i=0;i<TASKS;i++) assert(reserve_task(&s,i,0,50000,150000));
    assert(!reserve_task(&s,TASKS,0,1,1) && !reserve_task(&s,1,0,1,1));
    for(unsigned k=0;k<120000;k++){
        int i=pick(&s,k);
        assert(i==(int)(k%TASKS));
        ready(&s.tasks[i],k+1);
    }
    for(unsigned i=0;i<TASKS;i++){
        assert(s.tasks[i].slices==40000 && s.tasks[i].wait_max==2);
        s.tasks[i].state=SLEEPING;
        s.tasks[i].wake=120010;
    }
    s.tasks[1].state=BLOCKED;
    s.tasks[2].budget=0;
    assert(pick(&s,120009)==-1 && s.tasks[2].state==DEAD);
    assert(pick(&s,120010)==0 && s.tasks[1].state==BLOCKED);
    assert(pick(&s,150000)==-1);
    for(unsigned i=0;i<TASKS;i++) release_task(&s,i);
    assert(!s.pages && !reserve_task(&s,0,UINT64_MAX,1,2));
    s.tasks[0].generation=(UINT64_MAX>>8)-1;
    assert(reserve_task(&s,0,0,1,1));
    s.tasks[0].state=DEAD;
    release_task(&s,0);
    assert(s.tasks[0].state==RETIRED && !reserve_task(&s,0,0,1,1));
}
static void ipc(void){
    Scheduler s={0};
    Byte page[PAGE]={0};
    Task *a=s.tasks,*b=a+1;
    for(unsigned i=0;i<2;i++){
        assert(reserve_task(&s,i,0,8,10));
        Task *t=&s.tasks[i];
        t->type=MAILBOX;
        t->rights=i?RX:TX;
        t->partner=1-i;
        t->state=RUNNING;
        t->cpu=(Context){.ax=ABI,.di=token(t,i),.bx=i?RECEIVE:SEND,.dx=2,.si=USER_DATA,.cx=77};
    }
    U64 stale=a->cpu.di;
    assert(!allowed(b,1,stale,RX) && !allowed(a,0,stale,RX));
    assert(!user_span(USER_DATA,0) && !user_span(USER_DATA,65));
    assert(user_span(USER_DATA+PAGE-64,64));
    U64 bad[]={0,BASE,USER_CODE,USER_DATA-1,USER_DATA+PAGE-1,USER_TOP-2,UINT64_MAX};
    for(unsigned j=0;j<sizeof bad/sizeof *bad;j++){
        a->cpu.si=bad[j];
        assert(!message(&s,0,page,0) && !s.mail.count);
    }
    a->cpu.si=USER_DATA;
    a->cpu.ax++;
    assert(!message(&s,0,page,0));
    a->cpu.ax=ABI;
    a->cpu.di^=256;
    assert(!message(&s,0,page,0));
    a->cpu.di=stale;
    a->type=0;
    assert(!message(&s,0,page,0));
    a->type=MAILBOX;
    assert(message(&s,1,page,0) && b->state==BLOCKED);
    for(unsigned j=0;j<DEPTH;j++){
        page[0]=j+10;
        a->cpu.cx=77+j;
        assert(message(&s,0,page,1));
    }
    assert(b->state==READY && !message(&s,0,page,1) && s.mail.count==DEPTH);
    b->state=RUNNING;
    b->cpu.dx=1;
    assert(!message(&s,1,page,1) && s.mail.count==DEPTH);
    b->cpu.dx=2;
    for(unsigned j=0;j<DEPTH;j++){
        b->cpu.bx=RECEIVE;
        assert(message(&s,1,page,2) && page[0]==j+10 && b->cpu.cx==77+j);
        b->cpu.bx=REPLY;
        b->cpu.cx++;
        assert(!message(&s,1,page,2) && !s.replies.count);
        b->cpu.cx--;
        assert(message(&s,1,page,2));
        a->cpu.bx=COLLECT;
        assert(message(&s,0,page,2) && a->cpu.cx==77+j);
    }
    a->state=DEAD;
    release_task(&s,0);
    assert(!b->rights && !s.mail.count && !s.replies.count);
    assert(reserve_task(&s,0,3,1,1));
    a->state=RUNNING; a->type=MAILBOX; a->rights=TX;
    assert(!allowed(a,0,stale,TX) && allowed(a,0,token(a,0),TX));
}
int main(void){
    timing();
    ipc();
    puts("120000 slices, blocking, deadlines, IPC, stale rights and retirement OK");
}
