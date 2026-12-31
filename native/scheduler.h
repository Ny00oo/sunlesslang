#pragma once
#include "boot.h"

/* Fixed supervisor-owned slots on one CPU. One mailbox endpoint per task. */
enum { TASKS=TASK_SLOTS, TASK_PAGES=20, MESSAGE_MAX=64, DEPTH=4, ABI=1 };
#define USER_CODE (1ULL<<39)
#define USER_DATA (USER_CODE+4*PAGE)
#define USER_WORK (USER_CODE+8*PAGE)
#define USER_TOP (USER_CODE+7*PAGE)
enum { UNUSED, READY, RUNNING, SLEEPING, BLOCKED, DEAD, RETIRED };
enum { EXIT_TASK=1, YIELD_TASK, DELAY, SEND, RECEIVE, REPLY, COLLECT };
enum { TX=1, RX=2, MAILBOX=1 };
typedef struct {
    U64 r15,r14,r13,r12,r11,r10,r9,r8,bp,di,si,dx,cx,bx,ax;
    U64 vector,error,ip,cs,flags,sp,ss;
} Context;
_Static_assert(sizeof(Context)==176 && offsetof(Context,cs)==144,"trap layout");
typedef struct {
    Context cpu;
    U64 generation,ready_at,wake,deadline,wait_max;
    unsigned state,pages,rights,type,budget,slices,partner;
} Task;
typedef struct { U64 id; unsigned len; Byte data[MESSAGE_MAX]; } Message;
typedef struct { Message queue[DEPTH]; unsigned head,count; } Mail;
typedef struct {
    U64 kernel_sp;
    Task tasks[TASKS];
    Mail mail,replies;
    U64 pending;
    unsigned cursor,current,pages;
} Scheduler;
_Static_assert(sizeof(Scheduler)<=PAGE,"scheduler metadata");

static inline U64 token(const Task *t,unsigned i){return (t->generation<<8)|(i+1);}
static inline bool allowed(const Task *t,unsigned i,U64 handle,unsigned right){
    return t->state==RUNNING && t->type==MAILBOX && token(t,i)==handle &&
           (right==TX || right==RX) && (t->rights&right);
}
static inline bool user_span(U64 p,U64 size){
    return size && size<=MESSAGE_MAX && p>=USER_DATA && p<=USER_DATA+PAGE-size;
}
static inline void ready(Task *t,U64 now){
    t->ready_at=now;
    t->state=READY;
}
static inline bool reserve_task(Scheduler *s,unsigned i,U64 now,unsigned budget,unsigned ttl){
    if(i>=TASKS || !ttl || !budget || now>UINT64_MAX-ttl) return false;
    Task *t=&s->tasks[i];
    if(t->state!=UNUSED) return false;
    if(t->generation>=UINT64_MAX>>8){t->state=RETIRED;return false;}
    t->generation++;
    t->deadline=now+ttl;
    t->budget=budget;
    t->pages=TASK_PAGES;
    t->partner=TASKS;
    s->pages+=TASK_PAGES;
    ready(t,now);
    return true;
}
static inline void release_task(Scheduler *s,unsigned i){
    Task *t=&s->tasks[i];
    if(t->state!=DEAD) return;
    if(t->partner<TASKS){
        Task *peer=s->tasks+t->partner;
        peer->rights=0;
        peer->partner=TASKS;
        if(peer->state==BLOCKED) peer->state=DEAD;
        s->pending=0;
        for(unsigned j=0;j<sizeof(Mail);j++){
            ((volatile Byte *)&s->mail)[j]=0;
            ((volatile Byte *)&s->replies)[j]=0;
        }
    }
    s->pages-=t->pages;
    U64 gen=t->generation;
    for(unsigned j=0;j<sizeof *t;j++) ((volatile Byte *)t)[j]=0;
    t->generation=gen;
    if(gen==UINT64_MAX>>8) t->state=RETIRED;
}
static inline int pick(Scheduler *s,U64 now){
    for(unsigned i=0;i<TASKS;i++){
        Task *t=s->tasks+i;
        if(t->state<READY || t->state>BLOCKED) continue;
        if(now>=t->deadline || !t->budget){t->state=DEAD;continue;}
        if(t->state==SLEEPING && now>=t->wake) ready(t,t->wake);
    }
    for(unsigned k=0;k<TASKS;k++){
        unsigned i=(s->cursor+k)%TASKS;
        Task *t=s->tasks+i;
        if(t->state!=READY) continue;
        s->cursor=(i+1)%TASKS;
        s->current=i;
        U64 delay=now-t->ready_at;
        if(delay>t->wait_max) t->wait_max=delay;
        t->state=RUNNING;
        t->slices++;
        t->budget--;
        return (int)i;
    }
    return -1;
}
/* Data points to the kernel alias of the single private RW/NX page.
   Only the running task can mutate it. The checked request is copied once. */
static inline bool message(Scheduler *s,unsigned i,Byte *data,U64 now){
    Task *t=s->tasks+i;
    Context *r=&t->cpu;
    bool response=r->bx==REPLY || r->bx==COLLECT;
    Mail *m=response?&s->replies:&s->mail;
    if(r->ax!=ABI || !user_span(r->si,r->dx) || t->partner>=TASKS) return false;
    Byte *buf=data+(r->si-USER_DATA);
    if(r->bx==SEND || r->bx==REPLY){
        if(!allowed(t,i,r->di,response?RX:TX) || (response && r->cx!=s->pending)) return false;
        if(m->count>=DEPTH || !r->cx) return false;
        Message *out=&m->queue[(m->head+m->count)%DEPTH];
        out->id=r->cx;
        out->len=(unsigned)r->dx;
        for(unsigned j=0;j<out->len;j++) out->data[j]=buf[j];
        m->count++;
        if(response) s->pending=0;
        Task *peer=s->tasks+t->partner;
        if(peer->state==BLOCKED) ready(peer,now);
        return true;
    }
    if((r->bx!=RECEIVE && r->bx!=COLLECT) || !allowed(t,i,r->di,response?TX:RX) ||
       (!response && s->pending)) return false;
    if(!m->count){
        t->state=BLOCKED;
        return true;
    }
    Message *in=m->queue+m->head;
    if(in->len>r->dx) return false;
    for(unsigned j=0;j<in->len;j++) buf[j]=in->data[j];
    if(!response) s->pending=in->id;
    r->cx=in->id;
    r->dx=in->len;
    m->head=(m->head+1)%DEPTH;
    m->count--;
    return true;
}
