// Run only verified test modules. Exercise transitions in a single process.
#include "vm.h"
#include "resources.h"
#include "winhost.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "geometry.h"
#include "tiles.h"
#include "tiles3.h"
#include "lighting.h"
#include "physics_batch.h"
#include "motion_batch.h"
#include "navigation_batch.h"

#ifdef _WIN32
int sunless_main(int argc,char **argv){
#else
int main(int argc,char **argv){
#endif
    if(argc==2&&!strcmp(argv[1],"--tiles")) return tiles_test(false);
    if(argc==2&&!strcmp(argv[1],"--bench-tiles")) return tiles_test(true);
    if(argc==2&&!strcmp(argv[1],"--tiles3")) return tiles3_test(false);
    if(argc==2&&!strcmp(argv[1],"--bench-tiles3")) return tiles3_test(true);
    if(argc==2&&!strcmp(argv[1],"--lighting")) return lighting_test(false);
    if(argc==2&&!strcmp(argv[1],"--bench-lighting")) return lighting_test(true);
    if(argc==2&&!strcmp(argv[1],"--physics")) return physics_batch_test(false);
    if(argc==2&&!strcmp(argv[1],"--bench-physics")) return physics_batch_test(true);
    if(argc==2&&!strcmp(argv[1],"--motion")) return motion_test(false);
    if(argc==2&&!strcmp(argv[1],"--bench-motion")) return motion_test(true);
    if(argc==2&&!strcmp(argv[1],"--navigation")) return navigation_test(false);
    if(argc==2&&!strcmp(argv[1],"--bench-navigation")) return navigation_test(true);
    if(argc!=3||!read_module(argv[1])||!verify()) return 3;
    if(!strcmp(argv[2],"--geometry")) return geometry_test();
    if(!strcmp(argv[2],"--resources")){
        char *args[]={"Main","0"};
        allow_console=true;
        assert(grant_read("."));
        for(int pass=0;pass<2;pass++){
            assert(vm_begin(2,args,false)==VM_YIELDED);
            for(int i=0;i<10000&&resource_call(API_console_resources_UsedBytes,NULL)<44;i++)
                assert(vm_resume(1)==VM_YIELDED);
            assert(resource_call(API_console_resources_UsedBytes,NULL)==44);
            if(!pass) assert(vm_cancel()==4);
            else{
                Value stale={.type=Int,.i=1};
                assert(!resource_call(API_console_resources_Release,&stale));
                int status=VM_YIELDED;
                while(status==VM_YIELDED) status=vm_resume(1);
                assert(!status);
            }
            assert(!resource_call(API_console_resources_UsedBytes,NULL));
        }
        return 0;
    }
    char *main_args[]={"Main"};
    char *loop_args[]={"Spin","payload"};
    assert(vm_resume(1)==VM_INVALID&&vm_cancel()==VM_INVALID);
    assert(vm_begin(2,loop_args,false)==VM_YIELDED);
    assert(vm_begin(1,main_args,false)==VM_INVALID);
    assert(vm_resume(0)==VM_INVALID&&vm_resume(VM_QUANTUM+1)==VM_INVALID);
    assert(vm_resume(17)==VM_YIELDED&&vm_resume(19)==VM_YIELDED);
    assert(vm_cancel()==4&&vm_cancel()==VM_INVALID);
    assert(vm_resume(1)==VM_INVALID);
    // Stop immediately after CALL, before the callee has fetched an opcode.
    assert(vm_begin(1,main_args,false)==VM_YIELDED);
    int pc=0;
    for(int i=0;i<nfn;i++) if(!strcmp(functions[i].name,"Main")) pc=functions[i].start;
    while(pc<nc&&code[pc].code!=CALL){
        assert(vm_resume(1)==VM_YIELDED);
        pc++;
    }
    assert(pc<nc&&vm_resume(1)==VM_YIELDED);
    assert(vm_cancel()==4);
    unsigned quantum=(unsigned)atoi(argv[2]);
    assert(quantum&&quantum<=VM_QUANTUM);
    int status=vm_begin(1,main_args,false);
    while(status==VM_YIELDED) status=vm_resume(quantum);
    assert(vm_resume(1)==VM_INVALID);
    return status;
}
