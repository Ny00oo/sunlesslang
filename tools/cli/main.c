#include "api.h"
#include "cpu.h"
#include "sls.h"
#include "resources.h"
#include "thread_pool.h"
#include "jobs.h"
#include "sync.h"
#include "storage/store.h"
#include <errno.h>
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
#include <io.h>
#include <fcntl.h>
#endif
#include "diagnostic.h"
#ifdef _WIN32
#include "winhost.h"
#endif
#ifndef VM_ONLY
#include "project.h"
bool m2,m3;
#endif
static int sls_command(int argc,char **argv){
    if(argc!=3){ fprintf(stderr,"Expected one asset file\n"); return 2; }
    FILE *f=fopen(argv[2],"rb");
    if(!f){ perror(argv[2]); return 1; }
    char *data=malloc(SLS_SOURCE_LIMIT+1);
    if(!data){ fclose(f); return 1; }
    size_t n=fread(data,1,SLS_SOURCE_LIMIT+1,f);
    int failed=ferror(f);
    fclose(f);
    if(!strcmp(argv[1],"sla-check")){
        int fields[6];
        size_t offset=0;
        const char *why=failed?"read failed":animation_probe(data,n,fields,&offset);
        free(data);
        if(why){ fprintf(stderr,"SLA1 byte %zu: %s\n",offset,why); return 1; }
        return printf("{\"duration\":%d,\"loop\":%d,\"bones\":%d,\"keys\":%d,"
                      "\"bindings\":%d,\"events\":%d}\n",fields[0],fields[1],fields[2],
                      fields[3],fields[4],fields[5])<0;
    }
    SlsImage im;
    const char *error=failed?"read failed":sls_decode(data,n,&im);
    free(data);
    if(error){
        fprintf(stderr,"SLS1 byte %zu: %s\n",failed?(size_t)0:im.error_offset,error);
        return 1;
    }
    if(!strcmp(argv[1],"sls-check")){
        failed=printf("{\"width\":%u,\"height\":%u,\"format\":\"RGBA8\",\"bytes\":%zu,"
                      "\"commands\":%u,\"work\":%u",im.width,im.height,im.bytes,
                      im.commands,im.work)<0;
        if(im.atlas.count){
            SlsAtlas *a=&im.atlas;
            failed|=printf(",\"columns\":%u,\"frameWidth\":%u,\"frameHeight\":%u,"
                           "\"duration\":%u,\"loop\":%u,\"frames\":[",
                           a->columns,a->w,a->h,a->duration,a->loop)<0;
            for(unsigned i=0;i<a->count;i++){
                SlsFrame frame=a->frames[i];
                failed|=printf("%s{\"ms\":%d,\"x\":%d,\"y\":%d}",i?",":"",
                               frame.ms,frame.x,frame.y)<0;
            }
            failed|=printf("]")<0;
        }
        failed|=printf("}\n")<0;
    }else{
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
        failed=_setmode(_fileno(stdout),_O_BINARY)<0;
#endif
        if(!failed) failed=fwrite(im.rgba,1,im.bytes,stdout)!=im.bytes;
    }
    free(im.rgba);
    return failed || fflush(stdout)!=0;
}

static void print_usage(FILE *out){
    fputs("sla-check FILE.sla  Validate SLA1 animation and print JSON.\n",out);
    fputs("sls-check FILE.sls  Validate and report SLS1 metadata as JSON.\n"
          "sls-rgba FILE.sls   Write raw straight RGBA8 bytes to stdout.\n",out);
    fputs("--control pipe  Managed Main execution with all finite limits (internal supervisor mode).\n",out);
    fputs("app-info FILE.slb  Verify SLB4 and report Main permissions without execution.\n",out);
    fputs("--ai-guide list | json | TOPIC  Offline guides. Start with --ai-guide threads for M19.\n",out);
    fputs("--api-json     Print the standard library API catalog as JSON.\n",out);
    fputs("--api-version  Print host API version. --require-api X.Y.Z  Check compatibility before a command.\n",out);
    fputs("--save-root DIR --save-app ID   run/exec with private save:0 through save:3 slots\n",out);
#ifdef _WIN32
    fputs("--isolate-ms N  First option only. Run or exec in a Windows job with a hard deadline.\n",out);
    fputs("--ai-guide  Print the Sunless Engine 2D/3D game prompt and template\n",out);
#endif
#ifdef VM_ONLY
#ifdef SUNLESS_CLI
    fputs("sunless check SOURCE.sun | sunless build SOURCE.sun [-o NEW.slb] | sunless [permissions] [--steps N] run SOURCE.sun\n",out);
#endif
    fputs("sunless-vm [--steps N | --compiler-budget] [--allow console.write] [--allow-read DIR] [--allow-write DIR] exec FILE ENTRY [ARGS...] | verify FILE\n",out);
#else
    fputs("sunless [--steps N | --compiler-budget] [--allow console.write] [--allow-read DIR] [--allow-write DIR] run|exec ...\n"
          "sunless init NAME [--lib] | check [--json] | project --json | build | run\n"
          "sunless [--root DIR] check|check2|check3|check4 [--json] FILE | graph FILE | check --ast FILE\n"
          "sunless run FILE ENTRY [ARGS...] | build FILE NEW.slb | build-map FILE NEW.slb | verify FILE.slb | describe FILE NAME | exec FILE.slb ENTRY [ARGS...]\n",out);
#endif
    fputs("vm-batch FILE.slb ENTRY I32...  Isolated pure I32 calls (1..32 inputs, JSON).\n",out);
    fputs("--threads auto|N  Engine thread budget including main (1..256, capped by affinity).\n"
          "--single-thread   Same as --threads 1. Use the serial executor.\n"
          "--sync-info       Check native synchronization and snapshot lifetime.\n"
          "--jobs-info       Exercise native priorities and dependencies as JSON.\n"
          "--pool-info       Run two native rounds and report actual worker reuse as JSON.\n"
          "--cpu-info        Print CPU topology and selected thread budget as JSON.\n",out);
    fputs("--renderer software|opengl|auto  Graphics backend for run/exec (default software).\n",out);
    fputs("--vm-unlimited  Trusted run/exec: unlimited steps, expandable heap and call stack.\n"
          "--heap-mib N (1..32)  Guest object heap ceiling in MiB.\n"
          "--max-frames N (1..128)  Call frame ceiling including entry.\n"
          "--native-calls N (positive)  Maximum host calls.\n"
          "--io-bytes N (positive)  Combined guest file reads and writes.\n"
          "--timeout-ms N (positive)  Cooperative elapsed time limit for run or exec.\n",out);
    fputs("--steps N (0 = unlimited)  Decimal uint64 instruction budget, default 1000000.\n",out);
}
static int usage(void){
    print_usage(stderr);
    return 2;
}
#if defined(VM_ONLY) && defined(SUNLESS_CLI)
#include "cli_cmds.c"
#endif
// Host-only binary pipe. Use the same locked banks and quota as guest saves.
static int transfer_slot(int argc,char **argv){
    const char *slot=argv[2];
    if(strlen(slot)!=6||strncmp(slot,"save:",5)||slot[5]<'0'||slot[5]>'3') return usage();
    uint8_t *data=NULL;
    size_t size=0;
    int err;
    if(!strcmp(argv[1],"slot-get")){
        if(argc!=3) return usage();
        err=store_load(slot,SAVE_MAX,&data,&size);
        if(!err&&(fwrite(data,1,size,stdout)!=size||fflush(stdout))) err=EIO;
    }else{
        if(argc!=4||!argv[3][0]||strlen(argv[3])>8||
           argv[3][strspn(argv[3],"0123456789")]) return usage();
        size=(size_t)strtoul(argv[3],NULL,10);
        if(size>SAVE_MAX-SAVE_HEADER) return usage();
        if(!strcmp(argv[1],"slot-create")){
            size_t old=0;
            err=store_load(slot,SAVE_MAX,&data,&old);
            free(data);
            if(err!=ENOENT){
                fputs("Slot occupied or unavailable\n",stderr);
                return 2;
            }
        }
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
        if(_setmode(_fileno(stdin),_O_BINARY)==-1) return 2;
#endif
        data=malloc(size+1);
        if(!data) return 2;
        err=(fread(data,1,size+1,stdin)==size&&!ferror(stdin))?
            store_put(slot,data,size):EINVAL;
    }
    free(data);
    if(err) fprintf(stderr,"Slot transfer failed (%d)\n",err);
    return err?2:0;
}

static int task_guide(const char *topic){
    static const struct { const char *name,*text; } guides[]={
#include "ai_guides.h"
    };
    bool found=false;
    for(size_t i=0;i<sizeof guides/sizeof guides[0];i++){
        if(strcmp(topic,guides[i].name)) continue;
        found=true;
        const char *text=guides[i].text;
#ifdef _WIN32
        if(win_console(text,strlen(text))) continue;
#else
        if(fputs(text,stdout)!=EOF) continue;
#endif
        fputs("Cannot print task guide\n",stderr);
        return 2;
    }
    if(found) return fflush(stdout)==0?0:2;
    fputs("Unknown guide. Use --ai-guide list\n",stderr);
    return 2;
}

typedef struct {
    unsigned width,visits[CPU_THREAD_LIMIT],sums[CPU_THREAD_LIMIT];
    const void *ids[CPU_THREAD_LIMIT];
} PoolProbe;

static void probe_lane(void *data,unsigned lane,unsigned count){
    static _Thread_local unsigned tag;
    PoolProbe *probe=data;
    if(!lane) probe->width=count;
    if(!probe->visits[lane]) probe->ids[lane]=&tag;
    if(probe->ids[lane]!=&tag) return;
    probe->visits[lane]++;
    for(unsigned i=lane+1;i<=10000;i+=count) probe->sums[lane]+=i;
}

static int probe_pool(void){
    PoolProbe probe={0};
    for(unsigned round=0;round<2;round++)
        if(!engine_round(probe_lane,&probe)) return 2;
    unsigned sum=0;
    for(unsigned i=0;i<probe.width;i++){
        if(probe.visits[i]!=2) return 2;
        for(unsigned j=0;j<i;j++) if(probe.ids[i]==probe.ids[j]) return 2;
        sum+=probe.sums[i];
    }
    if(sum!=100010000) return 2;
    unsigned threads=cpu_current()->threads;
    engine_pool_close();
    printf("{\"threads\":%u,\"workers\":%u,\"rounds\":2,\"reused_workers\":%u,"
           "\"fallback\":%s,\"checksum\":%u}\n",threads,probe.width-1,probe.width-1,
           threads==probe.width?"false":"true",sum);
    return 0;
}

enum { PROBE_PARTS=64 };
static void job_probe(void *data,unsigned id,unsigned lane){
    (void)lane;
    unsigned long long *sums=data;
    if(id==PROBE_PARTS){
        for(unsigned i=0;i<id;i++) sums[id]+=sums[i];
    }else{
        for(unsigned i=id+1;i<=10000000;i+=PROBE_PARTS) sums[id]+=i;
    }
}

static int probe_jobs(void){
    Job jobs[PROBE_PARTS+1];
    unsigned ids[PROBE_PARTS];
    unsigned long long sums[PROBE_PARTS+1]={0};
    for(unsigned i=0;i<PROBE_PARTS;i++){
        ids[i]=i;
        jobs[i]=(Job){job_probe,(JobPriority)(i%3),NULL,0};
    }
    jobs[PROBE_PARTS]=(Job){job_probe,JOB_HIGH,ids,PROBE_PARTS};
    JobStats s;
    if(jobs_run(jobs,PROBE_PARTS+1,sums,&s)!=JOB_OK||sums[PROBE_PARTS]!=50000005000000ULL) return 2;
    printf("{\"threads\":%u,\"active_lanes\":%u,\"jobs\":%u,\"edges\":%u,\"checksum\":%llu}\n",
           s.width,s.active_lanes,s.completed,s.edges,sums[PROBE_PARTS]);
    return 0;
}

typedef struct {
    SyncAtomic visits,errors;
    SyncMutex *mutex;
    SyncBarrier *barrier;
    SyncSemaphore *slots;
    SyncBuffer *input;
    unsigned sum;
} SyncProbe;

static void sync_lane(void *data,unsigned lane,unsigned count){
    SyncProbe *p=data;
    (void)lane;
    bool ok=sync_retain(p->input);
    if(ok){
        bool acquired=sync_sem_take(p->slots,true);
        if(acquired){
            ok=sync_lock(p->mutex);
            if(ok){
                p->sum+=*(const unsigned char *)sync_data(p->input);
                ok=sync_unlock(p->mutex);
            }
            if(!sync_sem_post(p->slots)) ok=false;
        }else ok=false;
        sync_release(p->input);
    }
    sync_add(&p->visits,1);
    if(!sync_arrive(p->barrier)||sync_load(&p->visits)!=count||p->sum!=count*7||!ok)
        sync_add(&p->errors,1);
}

static int probe_sync(void){
    ThreadPool *pool=pool_start(cpu_current()->threads);
    unsigned width=pool_width(pool);
    SyncProbe p={0};
    unsigned char value=7;
    p.mutex=sync_mutex_new(1);
    p.barrier=sync_barrier_new(width);
    p.slots=sync_sem_new(2,2);
    p.input=sync_buffer_copy(&value,sizeof value);
    bool ok=p.mutex&&p.barrier&&p.slots&&p.input&&pool_round(pool,sync_lane,&p);
    pool_stop(&pool);
    sync_release(p.input);
    sync_sem_free(p.slots);
    sync_barrier_free(p.barrier);
    sync_mutex_free(p.mutex);
    if(!ok||sync_load(&p.errors)||sync_bytes()) return 2;
    printf("{\"threads\":%u,\"visits\":%u,\"sum\":%u,\"snapshot_bytes_after\":0}\n",
           width,sync_load(&p.visits),p.sum);
    return 0;
}

static int dispatch_inner(int argc,char **argv){
    if(argc>=2 && (!strcmp(argv[1],"sla-check") || !strcmp(argv[1],"sls-check") || !strcmp(argv[1],"sls-rgba"))) return sls_command(argc,argv);
    int original_argc=argc,thread_args=0;
    if(argc>=2&&!strcmp(argv[1],"--ai-guide")){
        if(argc==3) return task_guide(argv[2]);
        if(argc!=2) return usage();
#ifndef _WIN32
        return task_guide("list");
#endif
    }
    if(argc==2&&!strcmp(argv[1],"--api-json")){
        static const char *const lines[]={
#include "catalog.h"
        };
        for(size_t i=0;i<sizeof lines/sizeof lines[0];i++)
            if(puts(lines[i])==EOF) return 2;
        return fflush(stdout)==0?0:2;
    }
    if(argc==2&&!strcmp(argv[1],"--api-version")){puts(api_version());return 0;}
    if(argc==2&&!strcmp(argv[1],"--help")){
        print_usage(stdout);
        return 0;
    }
#ifdef _WIN32
    if(argc==2&&!strcmp(argv[1],"--ai-guide")){
        if(win_ai_guide()) return 0;
        diag_error("IO_ERROR","AI_GUIDE","Cannot print the embedded guide","Check stdout and the executable resources.");
        fputs("Cannot print the embedded guide\n",stderr);
        return 2;
    }
#endif
    if(argc==2 && !strcmp(argv[1],"--version")){
        puts("Sunless 0.7.0 M1 + M2 + M3 + M4.1 + M4.2 + M4.3 + M4.4 + M4.5 + M4.6 + M4.7 + M4.8 + M4.9 + M4.10 + M4.11 + M4.12 + M4.13 + M4.14 + M4.15 + M4.16 + M4.17 + M4.18 + M4.19 + M4.20 + M4.21 + M4.22 + M4.23 + M5.0 + M5.1 + M5.2 + M5.3 + M5.4 + M5.5 + M5.6 + M5.7 + M5.8 + M6.0 + M6.1 + M6.2 + M6.3 + M6.4a + M6.4b + M7.1 + M7.2 + M7.3 + M8.0 + M8.1 + M8.2 + M8.3 + M8.4 + M8.5 + M8.6 + M8.7 + M8.8 + M8.9 + M8.10 + M8.11b + M9.0 + M9.1 + M9.2b + M9.3 + M9.3b + M9.4 + M9.5 + M10.0 + M10.1 + M10.2 + M10.3 + M10.4 + M10.5 + M11.0 + M11.1 + M11.2 + M11.3 + M11.4 + M12.0 + M12.1 + M12.2 + M12.3 + M12.4 + M12.5 + M13.0 + M13.1 + M13.2 + M13.3 + M13.4 + M13.5 + M13.6 + M13.7 + M14.0 + M14.1 + M14.2 + M14.3 + M14.4 + M14.5 + M15.0 + M15.1 + M15.2 + M15.3 + M15.4 + M15.5 + M16.0 + M16.1 + M16.2 + M16.3 + M16.4 + M16.5 + M16.6 + M16.7 + M19.1 + M19.2 + M19.3 + M19.4 + M19.5 + M19.6 + M19.7 + M19.8 + M19.9 + M19.10 + M19.11 + M19.12 + M19.13 + M19.14 + M19.15 + M19.16 + M19.17 + M19.18 + M20.1 + M20.2 + M20.3 + M20.4 + M20.5 + M20.6 + M20.7 + M20.8 / SLB1 + SLB2 + SLB3 + SLB4");
        return 0;
    }
    const char *save_root=NULL,*save_app=NULL;
    const char *renderer=NULL;
    unsigned requested=0;
    bool threads_set=false;
    bool api_required=false,managed=false,unlimited=false;
    bool budget=false,compiler_budget=false,frames_set=false,time_set=false,heap_set=false;
    while(argc>=2){
        const char *opt=argv[1];
        if(!strcmp(opt,"--threads")||!strcmp(opt,"--single-thread")){
            if(threads_set) return usage();
            threads_set=true;
            int consumed=!strcmp(opt,"--threads")?2:1;
            if(argc<consumed+2||!cpu_parse(consumed==2?argv[2]:"1",&requested)) return usage();
            thread_args=consumed;argc-=consumed;argv+=consumed;
            continue;
        }
        if(!strcmp(opt,"--renderer")){
            if(renderer||argc<4) return usage();
            renderer=argv[2];
            if(strcmp(renderer,"software")&&strcmp(renderer,"auto")&&strcmp(renderer,"opengl"))
                return usage();
            argc-=2;argv+=2;
            continue;
        }
        if(!strcmp(opt,"--control")){
            if(managed||argc<4||strcmp(argv[2],"pipe")) return usage();
            managed=true;argc-=2;argv+=2;continue;
        }
        if(!strcmp(opt,"--require-api")){
            if(api_required||argc<4) return usage();
            if(!api_compatible(argv[2])){
                diag_error("CHECK_ERROR","SL-V002","Incompatible host API","Check --api-version and require a supported X.Y.Z.");
                fprintf(stderr,"SL-V002 incompatible host API (installed %s)\n",api_version());
                return 2;
            }
            api_required=true;
            argc-=2;argv+=2;
            continue;
        }
        if(!strcmp(opt,"--vm-unlimited")){
            if(unlimited) return usage();
            unlimited=true;
            argc--;argv++;
            continue;
        }
        if(!strcmp(opt,"--compiler-budget")){
            if(budget) return usage();
            budget=compiler_budget=true;
            argc--;argv++;
            continue;
        }
        if(!strcmp(opt,"--save-root")||!strcmp(opt,"--save-app")){
            const char **value=!strcmp(opt,"--save-root")?&save_root:&save_app;
            if(*value||argc<4) return usage();
            *value=argv[2];
            argc-=2;argv+=2;
            continue;
        }
        bool steps=!strcmp(opt,"--steps"),frames=!strcmp(opt,"--max-frames");
        bool timeout=!strcmp(opt,"--timeout-ms"),heap=!strcmp(opt,"--heap-mib");
        bool calls=!strcmp(opt,"--native-calls"),io=!strcmp(opt,"--io-bytes");
        if(!calls&&!io&&!steps&&!frames&&!timeout&&!heap&&strcmp(opt,"--allow")&&
           strcmp(opt,"--allow-write")&&strcmp(opt,"--allow-read")) break;
        if(argc<4) return usage();
        if(calls||io||steps||frames||timeout||heap){
            // strtoull alone would also accept signs and leading whitespace.
            if(!argv[2][0]||argv[2][strspn(argv[2],"0123456789")]) return usage();
            errno=0;
            unsigned long long n=strtoull(argv[2],NULL,10);
            if(errno==ERANGE||n>UINT64_MAX||(!steps&&!n)) return usage();
            if(calls||io){
                uint64_t *limit=calls?&vm_native_limit:&vm_io_limit;
                if(*limit) return usage();
                *limit=(uint64_t)n;
            }else if(steps){
                if(budget) return usage();
                instruction_limit=(uint64_t)n;
                budget=true;
            }else if(frames){
                if(frames_set||n>FRAMES) return usage();
                frames_set=true;
                vm_frame_limit=(unsigned)n;
            }else if(heap){
                if(heap_set||n>32) return usage();
                heap_set=true;
                heap_limit=(size_t)n*1024*1024;
            }else{
                if(time_set) return usage();
                time_set=true;
                vm_timeout_ms=(uint64_t)n;
            }
        }else if(!strcmp(argv[1],"--allow-write")){
            if(write_allowed()) return usage();
            if(!grant_write(argv[2])){
                diag_error("PERMISSION_ERROR","SL-F002","Invalid write directory","Use --allow-write with an accessible existing directory.");
                fputs("SL-F002 invalid write directory\n",stderr);
                return 2;
            }
        }else if(!strcmp(argv[1],"--allow-read")){
            if(read_allowed()) return usage();
            if(!grant_read(argv[2])){
                diag_error("PERMISSION_ERROR","SL-F002","Invalid read directory","Use --allow-read with an accessible existing directory.");
                fputs("SL-F002 invalid read directory\n",stderr);
                return 2;
            }
        }else{
            if(allow_console||strcmp(argv[2],"console.write")) return usage();
            allow_console=true;
        }
        argc-=2;argv+=2;
    }
    if(argc==2&&(!strcmp(argv[1],"--cpu-info")||!strcmp(argv[1],"--pool-info")||!strcmp(argv[1],"--jobs-info")||
                  !strcmp(argv[1],"--sync-info"))){
        if(original_argc!=2+thread_args) return usage();
        cpu_configure(cpu_plan(cpu_detect(),requested));
        if(!strcmp(argv[1],"--sync-info")) return probe_sync();
        if(!strcmp(argv[1],"--jobs-info")) return probe_jobs();
        if(!strcmp(argv[1],"--pool-info")) return probe_pool();
        const CpuPlan *p=cpu_current();
        printf("{\"physical_cores\":%u,\"logical_threads\":%u,\"mode\":\"%s\","
               "\"requested\":%u,\"threads\":%u,\"single_thread\":%s,\"workers\":0}\n",
               p->available.physical,p->available.logical,requested?"manual":"auto",requested,p->threads,
               p->threads==1?"true":"false");
        return 0;
    }
    if(argc>=2&&!strcmp(argv[1],"vm-batch")){
        if(argc<5||argc>36||managed||compiler_budget||unlimited||renderer||save_root||save_app||
           read_allowed()||write_allowed()||allow_console||vm_native_limit||vm_io_limit||
           !instruction_limit||instruction_limit>STEPS) return usage();
        cpu_configure(cpu_plan(cpu_detect(),requested));
        if(!read_module(argv[2])||!verify()){
            fputs("SL-B001 expected verified SLB module\n",stderr);
            return 3;
        }
        return vm_batch(argc-3,argv+3);
    }
    bool running=argc>=2&&(!strcmp(argv[1],"run")||!strcmp(argv[1],"exec"));
    if(threads_set&&(!running||managed||compiler_budget)) return usage();
    if(running) cpu_configure(cpu_plan(cpu_detect(),managed?1:requested));
    if(renderer){
        if(managed||compiler_budget||argc<3||(strcmp(argv[1],"run")&&strcmp(argv[1],"exec")))
            return usage();
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY)
        if(strcmp(renderer,"software")) win_renderer(!strcmp(renderer,"auto"));
#else
        if(!strcmp(renderer,"opengl")){
            fputs("Sunless: OpenGL 3.3 Core unavailable in this build.\n",stderr);
            return 2;
        }
#endif
    }
    if(unlimited){
        if(managed||budget||heap_set||frames_set||argc<3||
           (strcmp(argv[1],"run")&&strcmp(argv[1],"exec"))) return usage();
        instruction_limit=0;
        heap_limit=SIZE_MAX;
        vm_expand_frames=true;
    }
    if(managed&&(compiler_budget||argc!=4||strcmp(argv[1],"exec")||strcmp(argv[3],"Main")||
       !time_set||!budget||!instruction_limit||!frames_set||!heap_set||!vm_native_limit||!vm_io_limit))
        return usage();
    if((vm_native_limit||vm_io_limit||time_set||frames_set||heap_set)&&(compiler_budget||argc<2||
       (strcmp(argv[1],"run")&&strcmp(argv[1],"exec")))) return usage();
    bool slot=argc>=3&&(!strcmp(argv[1],"slot-get")||!strcmp(argv[1],"slot-create")||
                       !strcmp(argv[1],"slot-replace"));
    if(slot&&(!save_root||!save_app||budget||read_allowed()||allow_console)) return usage();
    if(save_root||save_app){
        if(!save_root||!save_app||compiler_budget||write_allowed()||argc<3||
           (!strcmp(argv[1],"exec")&&argc<4)||
           (!slot&&strcmp(argv[1],"run")&&strcmp(argv[1],"exec"))) return usage();
        if(!store_grant(save_root,save_app)){
            fputs("SL-F002 private save directory unavailable\n",stderr);
            return 2;
        }
    }
    if(slot) return transfer_slot(argc,argv);
    if(compiler_budget){
        if(argc!=6||strcmp(argv[1],"exec")||strcmp(argv[3],"Compile")) return usage();
        instruction_limit=UINT64_C(4000000000);
        heap_limit=64*1024*1024;
    }
#ifndef VM_ONLY
    if(argc>=2&&(!strcmp(argv[1],"init")||!strcmp(argv[1],"project")||
       (argc==2&&(!strcmp(argv[1],"check")||!strcmp(argv[1],"run")||!strcmp(argv[1],"build")))||
       (argc==3&&!strcmp(argv[1],"check")&&!strcmp(argv[2],"--json"))))
        return project_command(argc,argv);
    if(argc>=3&&!strcmp(argv[1],"--root")){
        source_root=argv[2];argc-=2;argv+=2;
    }
#endif
    if(argc<3) return usage();
    const char *cmd=argv[1];
    bool app_info=!strcmp(cmd,"app-info");
    bool only=app_info||!strcmp(cmd,"verify"),binary=only||!strcmp(cmd,"exec");
#ifndef VM_ONLY
    bool info=!strcmp(cmd,"describe");
    bool mapped=!strcmp(cmd,"build-map");
    bool build=mapped||!strcmp(cmd,"build"),run=!strcmp(cmd,"run"),check=!strcmp(cmd,"check");
    bool graph=!strcmp(cmd,"graph"),strict=mapped||graph||!strcmp(cmd,"check4");
    if(graph&&argc!=3) return usage();
    m2=!check;
    m3=strict||run||build||info||!strcmp(cmd,"check3");
    if(source_root&&(!m3||!strcmp(cmd,"check3"))) return usage();
#endif
    if(binary){
        if(only?argc!=3:argc<4) return usage();
        if(!read_module(argv[2])||!verify()){
            diag_error("VERIFY_ERROR","SL-B001","Invalid module","Check the SLB header, digest and bytecode or rebuild the module.");
            fputs("SL-B001 invalid module\n",stderr);
            return 3;
        }
        if(managed) return slb4?execute_managed():3;
        if(app_info){
            const Function *entry=NULL;
            for(int i=0;i<nfn;i++) if(!strcmp(functions[i].name,"Main")){
                if(entry) return 3;
                entry=&functions[i];
            }
            if(!slb4||!entry||entry->params||
               (entry->out!=Int&&!io_result(entry->out,WRITE_TEXT))||
               (entry->fx&~(FX_READ|FX_WRITE|FX_CONSOLE))){
                fputs("SL-J005 expected SLB4 Main() returning I32 or Result<Unit,IoError>\n",stderr);
                return 3;
            }
            printf("SLB4 Main %s%s%s%s\n",entry->out==Int?"I32":"Result<Unit,IoError>",
                   entry->fx&FX_CONSOLE?" console.write":"",
                   entry->fx&FX_READ?" fs.read":"",
                   entry->fx&FX_WRITE?" fs.write":"");
            return 0;
        }
        if(only){puts(slb4?"OK SLB4":effects?"OK SLB3":extended?"OK SLB2":"OK SLB1");return 0;}
        return execute(argc-3,argv+3);
    }
#ifdef VM_ONLY
#ifdef SUNLESS_CLI
    return handle_vm_only_cli(argc,argv);
#else
    return usage();
#endif
#else
    if(!m3&&!info&&!build&&!run&&!check&&strcmp(cmd,"check2")) return usage();
    bool checking=!info&&!build&&!run;
    bool ast=check&&argc==4&&!strcmp(argv[2],"--ast");
#ifdef SUNLESS_X11
    char *single[]={argv[0],argv[1],argv[2],"Main",NULL};
    if(run&&argc==3){argc=4;argv=single;}
#endif
    if(((build||info)&&argc!=4)||(run&&argc<4)||(checking&&(argc>4||
       (argc==4&&!ast&&strcmp(argv[2],"--json"))))) return usage();
    const char *file=argv[checking?argc-1:2];
    if(!load(file)){
        diag_error("IO_ERROR","INPUT","Cannot read input (limit 1 MiB)","Check the input path, size and permissions.");
        fputs("Cannot read input (limit 1 MiB)\n",stderr);
        return 2;
    }
    if(m3&&strcmp(cmd,"check3")) load_project(file,strict);
    else if(lex()){parse(); analyze();}
    if(graph&&!errors){graph_json();return 0;}
    if(checking||errors){report(file,checking&&argc==4,ast);return errors?1:0;}
    if(!no&&(template_count||type_template_count)){
        if(info) return describe(argv[3]);
        diag_error("COMPILE_ERROR","SL-J005","No concrete entry point","Define a concrete entry point.");
        fputs("SL-J005 no concrete entry point\n",stderr);return 1;
    }
    if(!emit_module()||!lower()||!verify()){
        diag_error("COMPILE_ERROR","SL-B001","Module verification failed","Inspect the emitted code and module limits.");
        fputs("SL-B001 module verification failed\n",stderr);
        return 3;
    }
    if(info) return describe(argv[3]);
    if(build){
        if(!(mapped?build_map(argv[3]):save_module(argv[3]))){
            diag_error("IO_ERROR","OUTPUT","Cannot create new module","Choose a new path in an existing writable directory.");
            fputs("Cannot create new module\n",stderr);
            return 2;
        }
        return 0;
    }
    return execute(argc-3,argv+3);
#endif
}

static int dispatch(int argc,char **argv){
    int status=dispatch_inner(argc,argv);
    engine_pool_close();
    return status;
}

#ifdef _WIN32
int sunless_main(int argc,char **argv){
#else
int main(int argc,char **argv){
#endif
#ifdef SUNLESS_X11
    extern int linux_menu(int (*run)(int,char **));
    if(argc==1) return linux_menu(dispatch);
#endif
    // Keep the original argv even though dispatch consumes leading options.
    int i=1;
    while(i<argc&&!strncmp(argv[i],"--",2)&&strcmp(argv[i],"--version")&&strcmp(argv[i],"--ai-guide"))
        i+=(!strcmp(argv[i],"--compiler-budget")||!strcmp(argv[i],"--vm-unlimited")||!strcmp(argv[i],"--single-thread"))?1:2;
    const char *cmd=i<argc?argv[i]:NULL;
    const char *path=i+1<argc&&strcmp(cmd,"--ai-guide")?argv[i+1]:NULL;
    if(path&&!strncmp(path,"--",2)) path=i+2<argc?argv[i+2]:NULL;
    diag_input(cmd,path);
    if(path&&cmd&&strcmp(cmd,"exec")&&strcmp(cmd,"verify")) diag_site(path,0,0);
    int status=dispatch(argc,argv);
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY)
    if(win_renderer_failed()&&!status) status=4;
#endif
    diag_finish(argc,argv,status);
    return status;
}
