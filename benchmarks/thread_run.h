// Compiled only for the standalone M19.16 runner. One process per sample.
#include "values.h"
#include "resources.h"
#include "cpu.h"
unsigned benchmark_pool_width(void);

enum { ITEMS=8, ASSET_SIZE=256*1024 };
static bool load_assets(long long *duration){
    Value input[ITEMS],tickets[ITEMS],handles[ITEMS];
    for(int i=0;i<ITEMS;i++){
        size_t bytes=sizeof(Object)+ASSET_SIZE;
        if(!vm_reserve(bytes)) return false;
        Object *o=calloc(1,bytes);
        if(!o) return false;
        o->refs=1;
        o->bytes=bytes;
        memset(o+1,17+i,ASSET_SIZE);
        input[i]=(Value){.type=Text,.obj=o};
    }
    long long start=ticks();
    for(int i=0;i<ITEMS;i++){
        int id=resource_call(API_console_resources_BufferAsync,input+i);
        if(!id) return false;
        tickets[i]=(Value){.i=id};
    }
    for(int i=0;i<ITEMS;i++){
        int id=resource_call(API_console_resources_AwaitLoad,tickets+i);
        if(!id) return false;
        handles[i]=(Value){.i=id};
    }
    *duration=ticks()-start;
    for(int i=0;i<ITEMS;i++){
        Value pair[]={handles[i],{.i=ASSET_SIZE-1}};
        if(resource_call(API_console_resources_BufferByte,pair)!=17+i) return false;
        drop(input[i]);
    }
    return true;
}

#ifdef _WIN32
int sunless_main(int argc,char **argv){
    LARGE_INTEGER f;
    if(!QueryPerformanceFrequency(&f)) return 2;
    hz=f.QuadPart;
#else
int main(int argc,char **argv){
#endif
    CpuTopology hw=cpu_detect();
    if(argc==2&&!strcmp(argv[1],"info")){
        printf("%u %u\n",hw.physical,hw.logical);
        return 0;
    }
    unsigned n;
    if(argc!=5||!cpu_parse(argv[4],&n)||!n) return 2;
    CpuPlan plan=cpu_plan(hw,n);
    if(plan.threads!=n) return 3;
    cpu_configure(plan);
    bool quick=!strcmp(argv[3],"smoke");
    bool flat=!strcmp(argv[2],"2d"),lit=!strcmp(argv[2],"lit");
    if((!flat&&!lit&&strcmp(argv[2],"3d"))||(!quick&&strcmp(argv[3],"full"))) return 4;
    long long start=ticks();
    if(!read_module(argv[1])||!verify()) return 5;
    long long module=ticks()-start;
    if(execute_main()!=0) return 6;
    long long loading;
    if(!load_assets(&loading)||benchmark_pool_width()!=n) return 7;
    Raster3D *r=flat?NULL:calloc(1,sizeof *r);
    if(!flat&&!r) return 8;
    for(int i=0;i<256;i++){
        tile[4*i]=i;
        tile[4*i+1]=180;
        tile[4*i+2]=240;
        tile[4*i+3]=i%2?255:128;
    }
    int count=quick?6:N;
    long long samples[N];
    unsigned hashes[N];
    for(int i=-count/2;i<count;i++){
        start=ticks();
        if(!draw(r,lit,(i+60)%60)) return 9;
        long long stop=ticks();
        if(i==-count/2){puts("READY");fflush(stdout);}
        if(i<0) continue;
        samples[i]=stop-start;
        unsigned hash=2166136261u;
        for(int j=0;j<W*H;j++) hash=(hash^pixels[j])*16777619u;
        hashes[i]=hash;
    }
    printf("%lld %lld %lld %lld %u\n",hz,peak(),module,loading,benchmark_pool_width());
    for(int i=0;i<count;i++) printf("%lld %08x\n",samples[i],hashes[i]);
    resource_clear();
    parallel_close();
    free(r);
    return 0;
}
