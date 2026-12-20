// Test-only observer. Compiled with instrumented copies of parser.c and modules.c.
#include "sun.h"
#include "diagnostics.c"
bool m2=true,m3=true;
// Keep semantic analysis and generic replay outside this syntax comparison.
void __wrap_analyze(void){}
typedef struct {int kind,base,first,limit;} Node;
static Node arena[3*LIMIT];
int used;
static int targets[LIMIT+2];
void bind_site(int site,int target){
    if(site<1||site>LIMIT||target<1||target>LIMIT||targets[site]) abort();
    targets[site]=target;
}
int keyword(int i){
    static const char *names[]={
        "module","use","as","pub","record","variant","const","op","system","proc",
        "async","types","requires","in","read","edit","fx","out","do","give","next",
        "let","var","set","run","try","spawn","await","when","else","while","for",
        "from","until","return","group","end","if","make","get","with","match",
        "tag","take","value","true","false","unit","_",NULL};
    for(int j=0;names[j];j++) if(is(i,names[j])) return 100+j;
    return 1;
}
void observe(int kind,int first,int limit,int base){
    if(!kind||file_id[first]) return;
    if(used>=3*LIMIT||first<1||limit<=first||limit>nt||base>used) abort();
    arena[used++]=(Node){kind,base,first-1,limit-1};
}
int main(int argc,char **argv){
    if((argc!=3&&argc!=4)||!load(argv[1])) return 2;
    if(*argv[2]) source_root=argv[2];
    load_project(argv[1],false);
    if(errors){
        Issue d=list[0];
        printf("E %s %d %d %d %d %s\n",d.code,tok[d.a].a,tok[d.b].b,
               d.ref?tok[d.ref].a:-1,d.ref?tok[d.ref].b:-1,*d.want?d.want:"-");
        return 0;
    }
    if(argc==4){
        for(int i=1;i<=nt;i++) if(targets[i]){
            Token a=tok[i],b=tok[targets[i]];
            printf("L %d %d %d %d\n",a.a,a.b,b.a,b.b);
        }
        return 0;
    }
    int stop=project?modules[0].last:nt;
    observe(200,1,stop,0);
    for(int i=1;i<=stop;i++){
        int k=tok[i].kind;
        if(k==Word) k=keyword(i);
        if(k==Sym) k=is(i,":=")?61:src[tok[i].a];
        printf("T %d %d %d\n",k,tok[i].a,tok[i].b);
    }
    for(int i=0;i<used;i++){
        Node n=arena[i];
        printf("N %d %d %d %d\n",n.kind,n.base,n.first,n.limit);
    }
}
