#include "thread_pool.h"
#include "cpu.h"
#include <assert.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#endif

unsigned pool_fail_lane;
typedef struct {
    ThreadPool *pool;
    unsigned width,visits[8];
    const void *ids[8];
} Check;

static void visit(void *ctx,unsigned lane,unsigned count){
    static _Thread_local int identity;
    Check *c=ctx;
    assert(lane<count && count==c->width);
    if(!c->visits[lane]) c->ids[lane]=&identity;
    assert(c->ids[lane]==&identity);
    c->visits[lane]++;
    assert(!pool_round(c->pool,visit,c));
    if(c->pool) assert(!pool_stop(&c->pool));
    if(!lane) engine_pool_close();
}

static void exercise(unsigned width,unsigned rounds){
    ThreadPool *p=pool_start(width);
    Check c={.pool=p,.width=width};
    assert(pool_width(p)==width);
    assert(!pool_round(p,NULL,&c));
    for(unsigned i=0;i<rounds;i++){
        assert(pool_round(p,visit,&c));
        for(unsigned j=0;j<width;j++){
            assert(c.visits[j]==i+1);
            for(unsigned k=0;k<j;k++) assert(c.ids[k]!=c.ids[j]);
        }
    }
    assert(pool_stop(&p)&&!p&&pool_stop(&p));
}

int main(void){
    assert(!pool_start(0)&&!pool_start(CPU_THREAD_LIMIT+1));
    exercise(1,10);
    exercise(4,2000);
#ifdef _WIN32
    DWORD before,after;
    assert(GetProcessHandleCount(GetCurrentProcess(),&before));
#endif
    for(unsigned i=0;i<40;i++){
        exercise(3,0);
        exercise(4,5);
        pool_fail_lane=1+i%3;
        assert(!pool_start(4));
        pool_fail_lane=0;
    }
    cpu_configure(cpu_plan((CpuTopology){4,4},4));
    pool_fail_lane=3;
    Check serial={.width=1};
    assert(engine_round(visit,&serial));
    pool_fail_lane=0;
    assert(engine_round(visit,&serial)&&serial.visits[0]==2);
    engine_pool_close();
    Check parallel={.width=4};
    assert(engine_round(visit,&parallel));
    assert(engine_round(visit,&parallel));
    engine_pool_close();
    engine_pool_close();
#ifdef _WIN32
    assert(GetProcessHandleCount(GetCurrentProcess(),&after));
    assert(after==before);
#endif
    puts("Pool reuse, startup rollback, serial fallback and teardown OK");
}
