// Test-only target selection. Keep the production parser, emitter, lowerer,
// verifier and serializer unchanged even for sources normally saved as SLB1-3.
#include "vm.h"

bool m2=true,m3=true;

int main(int argc,char **argv){
    if(argc!=4||!load(argv[1])) return 2;
    if(*argv[2]) source_root=argv[2];
    load_project(argv[1],false);
    if(errors||!no) return 1;
    extended=slb4=true;
    return emit_module()&&lower()&&verify()&&save_module(argv[3])?0:3;
}
