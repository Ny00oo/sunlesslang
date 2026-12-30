// Static bootstrap for a relocatable musl runtime on x86_64 Linux.
#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int main(int argc,char **argv){
    char root[4096],loader[4200],engine[4200],libs[4200];
    ssize_t n=readlink("/proc/self/exe",root,sizeof root-1);
    if(n<=0||n>=(ssize_t)sizeof root-1) return 2;
    root[n]=0;
    char *slash=strrchr(root,'/');
    if(!slash) return 2;
    *slash=0;
    if(strchr(root,':')){fputs("Use a folder without ':' in its name.\n",stderr);return 2;}
    if(argc==1&&chdir(root)) return 2;
    snprintf(libs,sizeof libs,"%s/linux",root);
    snprintf(loader,sizeof loader,"%s/linux/ld-musl-x86_64.so.1",root);
    snprintf(engine,sizeof engine,"%s/linux/sunless-linux",root);
    char **args=calloc((size_t)argc+4,sizeof *args);
    if(!args) return 2;
    args[0]=loader;args[1]="--library-path";args[2]=libs;args[3]=engine;
    for(int i=1;i<argc;i++) args[i+3]=argv[i];
    execv(loader,args);
    perror("Sunless Linux loader");
    return 2;
}
