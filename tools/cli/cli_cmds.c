// Included by main.c in the standalone, driver-equipped VM build.
#include "cli_host.h"
#include "values.h"
#include "packer.h"

// Accept Windows separators at the CLI boundary. Guest paths remain unchanged.
static bool cli_relative(const char *arg,char path[4096]){
    while(arg[0]=='.'&&(arg[1]=='/'||arg[1]=='\\')) arg+=2;
    size_t n=strlen(arg);
    if(!n||n>=4096||strchr(arg,':')) return false;
    for(size_t i=0;i<=n;i++) path[i]=arg[i]=='\\'?'/':arg[i];
    for(const char *p=path;;){
        size_t len=strcspn(p,"/");
        if(!len||(len==1&&*p=='.')||(len==2&&!memcmp(p,"..",2))) return false;
        if(!p[len]) return true;
        p+=len+1;
    }
}

static int compile_in_workspace(CliWork *work,const char *src,const char *dest){
    if(!sunless_pack_sources(src,"input")||!cli_grant_compiler(work)){
        diag_error("COMPILE_ERROR","SL-C001","Cannot pack source graph","Check module names, imports, encoding and the 1 MiB bundle limit.");
        fprintf(stderr,"SL-C001 cannot pack source graph: %s\n",src);
        return 1;
    }
    size_t length=0;
    const unsigned char *driver=cli_driver(&length);
    if(!read_module_from_memory(driver,length)||!slb4||!verify()){
        diag_error("VERIFY_ERROR","SL-B001","Invalid embedded driver","Reinstall the compiler.");
        fputs("SL-B001 invalid embedded driver\n",stderr);
        return 3;
    }
    char *args[]={"Compile","input","output.slb"};
    cli_compiling=true;
    int status=execute(3,args);
    cli_compiling=false;
    if(status) return status;
    if(!read_module(work->module)||!slb4||!verify()){
        diag_error("VERIFY_ERROR","SL-B001","Invalid compiler output","Inspect the emitted SLB4 file.");
        fputs("SL-B001 invalid compiler output\n",stderr);
        return 3;
    }
    if(dest){
        // Publish the exact verified bytes. Never reopen the temporary file.
        const unsigned char *image=cli_module_image(&length);
        if(!cli_grant_destination()||write_asset(dest,image,length)){
            diag_error("IO_ERROR","SL-C003","Cannot create new output","Choose an unused output path under a writable directory.");
            fprintf(stderr,"SL-C003 cannot create new output: %s\n",dest);
            return 1;
        }
    }
    return 0;
}

static int compile_source(const char *src,const char *dest){
    CliWork work={0};
    uint64_t steps=instruction_limit;
    size_t bytes=heap_limit;
    bool console=allow_console;
    instruction_limit=UINT64_C(4000000000);
    heap_limit=64*1024*1024;
    allow_console=false;
    int status=1;
    if(cli_start(&work)) status=compile_in_workspace(&work,src,dest);
    else{
        diag_error("IO_ERROR","SL-C004","Cannot open private workspace","Check the temporary directory and available space.");
        fputs("SL-C004 cannot open private workspace\n",stderr);
    }
    if(!cli_finish(&work)){
        diag_error("IO_ERROR","SL-C005","Cannot clean compiler workspace","Check temporary directory permissions.");
        fputs("SL-C005 cannot clean compiler workspace\n",stderr);
        status=1;
    }
    instruction_limit=steps;
    heap_limit=bytes;
    allow_console=console;
    cli_reset_stats();
    return status;
}

int handle_vm_only_cli(int argc,char **argv){
    bool build=argc>=2&&!strcmp(argv[1],"build");
    bool run=argc>=2&&!strcmp(argv[1],"run");
    bool check=argc>=2&&!strcmp(argv[1],"check");
    if((!build&&!run&&!check)||(argc!=3&&!(build&&argc==5&&!strcmp(argv[3],"-o")))) return usage();
    char source[4096],target[4096];
    if(!cli_relative(argv[2],source)) return usage();
    size_t n=strlen(source);
    if(n<=4||_stricmp(source+n-4,".sun")) return usage();
    if(run||check){
        int status=compile_source(source,NULL);
        if(!status&&run) status=execute_main();
        cli_release_map();
        return status;
    }
    if(argc==5){
        if(!cli_relative(argv[4],target)) return usage();
    }else{
        memcpy(target,source,n-4);
        memcpy(target+n-4,".slb",5);
    }
    int status=compile_source(source,target);
    cli_release_map();
    return status;
}
