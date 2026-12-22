#include "vm.h"
#include "diagnostic.h"
#ifdef _WIN32
#include "winhost.h"
#define SHA256 win_sha256
#define module_file win_module
#else
#include <openssl/sha.h>
#define module_file fopen
#endif
#include <ctype.h>
Function functions[OPS];
Ins code[CODEMAX];
int nc,nfn;
bool effects,allow_console,slb4;
char names[BYTES+LIMIT+1];

enum { CAP=4*BYTES };
static unsigned char buf[CAP];
static int cursor,end;
static bool ok;
static void put(uint32_t x){
    if(cursor>CAP-36){ok=false;return;}
    for(int i=0;i<4;i++){buf[cursor++]=(unsigned char)x;x>>=8;}
}
static int32_t get(void){
    if(cursor>end-4){ok=false;return 0;}
    uint32_t x=0;
    for(int i=0;i<4;i++) x|=(uint32_t)buf[cursor++]<<(8*i);
    return x<=INT32_MAX?(int32_t)x:(int32_t)((int64_t)x-4294967296LL);
}
static char strings[BYTES+LIMIT];
static size_t used;

static void put_string(const char *s){
    int n=(int)strlen(s);
    put((uint32_t)n);
    if(cursor>CAP-32-n){ok=false;return;}
    memcpy(buf+cursor,s,(size_t)n); cursor+=n;
}
static bool read_string(char *dest,size_t cap){
    int n=get();
    if(!ok||n<0||(size_t)n>=cap||cursor>end-n||memchr(buf+cursor,0,(size_t)n)) return false;
    memcpy(dest,buf+cursor,(size_t)n);
    dest[n]=0;cursor+=n;
    return valid_utf8(dest);
}
static bool identifier(const char *s){
    if(!*s||isdigit((unsigned char)*s)) return false;
    for(;*s;s++) if(!isalnum((unsigned char)*s)&&*s!='_') return false;
    return true;
}
// Functions and concrete type names can carry type arguments.
static bool name_part(const char **at,int depth){
    if(depth>18) return false;
    const char *s=*at;
    for(;;){
        if(!isalpha((unsigned char)*s)&&*s!='_') return false;
        while(isalnum((unsigned char)*s)||*s=='_') s++;
        if(*s!='.') break;
        s++;
    }
    if(*s=='<'){
        do{
            s++;
            if(!name_part(&s,depth+1)) return false;
        }while(*s==',');
        if(*s!='>') return false;
        s++;
    }
    *at=s;return true;
}
static bool specialized_name(const char *s){return name_part(&s,0)&&!*s;}
// Type arguments must already exist in the concrete type table.
static bool layout_name(const char *s,int prior){
    if(!specialized_name(s)) return false;
    const char *p=strchr(s,'<');
    if(!p) return true;
    int count=0;
    do{
        const char *start=++p;
        if(++count>TYPE_ARGS||!name_part(&p,1)) return false;
        int i=Int;
        for(;i<prior;i++){
            const char *name=type_name((Type)i);
            if(strlen(name)==(size_t)(p-start)&&!memcmp(start,name,(size_t)(p-start))) break;
        }
        if(i==prior) return false;
    }while(*p==',');
    return *p=='>'&&!p[1];
}
static bool getname(char *s){return read_string(s,NAMECAP)&&identifier(s);}
static void write_types(void){
    put(ntypes);
    for(int i=FirstUser;i<ntypes;i++){
        Data *d=data+i;
        put_string(d->name);
        put(d->element?6:d->reader?5:d->view?4:d->binary?3:d->record?1:d->result?2:0);put(d->count);
        for(int j=0;j<d->count;j++){
            Arm *a=d->arms+j;
            put_string(a->name);put(a->count);
            for(int k=0;k<a->count;k++){
                put_string(a->field[k]);put(a->types[k]);
            }
        }
    }
}
static bool read_types(void){
    ntypes=get();
    if(ntypes<FirstUser||ntypes>MAXTYPE) return false;
    for(int i=FirstUser;i<ntypes;i++){
        Data *d=data+i;
        if(!read_string(d->name,LABEL)) return false;
        int kind=get();
        if(kind==6){
            if(!slb4||get()!=0||strncmp(d->name,"List<",5)) return false;
            for(int j=FirstUser;j<i;j++) if(!strcmp(data[j].name,d->name)) return false;
            for(int j=Int;j<i;j++){
                char expected[LABEL+8];
                snprintf(expected,sizeof expected,"List<%s>",type_name((Type)j));
                if(strcmp(expected,d->name)) continue;
                if(data[j].view||!strcmp(data[j].name,"Option<ByteView>")||data[j].depth>=16) return false;
                d->element=(Type)j;
                d->depth=data[j].depth+1;
                break;
            }
            if(!d->element) return false;
            continue;
        }
        if(!strncmp(d->name,"List<",5)) return false;
        if(kind>=3&&kind<=5){
            if(!slb4||strcmp(d->name,kind==3?"Bytes":kind==4?"ByteView":"FileReader")||get()!=0) return false;
            for(int k=FirstUser;k<i;k++) if(!strcmp(data[k].name,d->name)) return false;
            d->binary=kind==3;
            d->view=kind==4;
            d->reader=kind==5;
            continue;
        }
        if(!strcmp(d->name,"Bytes")||!strcmp(d->name,"ByteView")||!strcmp(d->name,"FileReader")) return false;
        if(kind<0||kind>2) return false;
        d->record=kind==1;d->result=kind==2;d->copy=true;d->depth=1;
        d->count=get();
        if(d->count<1||d->count>MEMBERS||(d->record&&d->count!=1)) return false;
        for(int k=Int;k<i;k++) if(!strcmp(type_name((Type)k),d->name)) return false;
        bool option=!strncmp(d->name,"Option<",7);
        bool generic_type=d->result||option;
        if(!generic_type&&!layout_name(d->name,i)) return false;
        for(int j=0;j<d->count;j++){
            Arm *a=d->arms+j;
            if(!read_string(a->name,LABEL)) return false;
            if(d->record?a->name[0]!=0:!identifier(a->name)) return false;
            for(int k=0;k<j;k++) if(!strcmp(a->name,d->arms[k].name)) return false;
            a->count=get();
            if(a->count<0||a->count>MEMBERS) return false;
            for(int k=0;k<a->count;k++){
                if(!read_string(a->field[k],LABEL)) return false;
                if(generic_type?a->field[k][0]!=0:!identifier(a->field[k])) return false;
                for(int l=0;l<k;l++) if(!strcmp(a->field[k],a->field[l])) return false;
                int t=get();
                if(t<Int||t>=i) return false;
                if(data[t].view&&!option) return false;
                if(!strcmp(data[t].name,"Option<ByteView>")) return false;
                a->types[k]=(Type)t;
                if(!copyable((Type)t)) d->copy=false;
                if(data[t].depth>=d->depth) d->depth=data[t].depth+1;
            }
        }
        if(d->depth>16) return false;
        if(generic_type){
            Arm *a=d->arms;
            if(d->record||d->count!=2||a[0].count!=1||a[1].count!=(int)d->result||
               strcmp(a[0].name,d->result?"Ok":"Some")||strcmp(a[1].name,d->result?"Err":"None")) return false;
            char expected[2*LABEL+16];
            if(d->result) snprintf(expected,sizeof expected,"Result<%s,%s>",type_name(a[0].types[0]),type_name(a[1].types[0]));
            else snprintf(expected,sizeof expected,"Option<%s>",type_name(a[0].types[0]));
            if(strcmp(expected,d->name)) return false;
        }
    }
    return ok;
}
static void write_extra(int i){
    if(code[i].code==UNPACK){
        Pattern b=patterns[i];put(b.first);put(b.count);put(b.index);
    }else if(code[i].code==VALUE){
        const Operand *d=operands+i;
        put(d->op);put(d->out);put(d->slot);put(d->n);
        for(int j=0;j<d->n;j++){put(d->input[j]);put(d->field[j]);}
        if(d->op==VTEXT) put_string(d->text);
        if(d->op==VNUM){put((uint32_t)d->bits);put((uint32_t)(d->bits>>32));}
    }
}
static bool read_extra(int i){
    if(code[i].code==UNPACK){
        Pattern *b=patterns+i;b->first=get();b->count=get();b->index=get();
    }else if(code[i].code==VALUE){
        Operand *d=operands+i;
        d->op=get();d->out=get();d->slot=get();d->n=get();
        if(d->n<0||d->n>MEMBERS+1) return false;
        for(int j=0;j<d->n;j++){
            int t=get(),field=get();
            if(t<Int||t>=ntypes||field<0||field>=MEMBERS) return false;
            d->input[j]=(unsigned char)t;d->field[j]=(unsigned char)field;
        }
        if(d->op==VTEXT){
            if(!read_string(strings+used,sizeof strings-used)) return false;
            d->text=strings+used;used+=strlen(d->text)+1;
        }
        if(d->op==VNUM){
            d->bits=(uint32_t)get();
            d->bits|=(uint64_t)(uint32_t)get()<<32;
        }
    }
    return ok;
}
bool save_module(const char *file){
    return save_module_hashed(file,NULL);
}
bool save_module_hashed(const char *file,unsigned char *digest){
    cursor=0;ok=true;
    put(slb4?0x34424c53:effects?0x33424c53:extended?0x32424c53:0x31424c53);put((uint32_t)nfn);put((uint32_t)nc);
    if(extended) write_types();
    for(int i=0;i<nfn;i++){
        Function *f=functions+i;
        put_string(f->name); put(f->stop); put(f->params); put(f->reads); put(f->count); put(f->out);
        if(effects) put(f->fx);
        for(int j=0;j<f->count;j++) put(f->types[j]);
        for(int j=f->reads;j<f->params;j++) put_string(f->edits[j]);
    }
    for(int i=0;i<nc;i++){
        put(code[i].code); put(code[i].arg); put(code[i].line); put(code[i].col);
        if(extended) write_extra(i);
    }
    if(!ok||!SHA256(buf,(size_t)cursor,buf+cursor)) return false;
    if(digest&&!SHA256(buf,(size_t)cursor+32,digest)) return false;
    FILE *out=module_file(file,"wbx");
    if(!out) return false;
    bool complete=fwrite(buf,1,(size_t)cursor+32,out)==(size_t)cursor+32;
    return fclose(out)==0 && complete;
}
static bool decode_module(size_t length);
bool read_module(const char *file){
    FILE *in=module_file(file,"rb");
    if(!in){
        diag_error("IO_ERROR","SL-B001","Cannot open module","Check the module path and file permissions.");
        return false;
    }
    int n=(int)fread(buf,1,CAP,in);
    bool complete=fgetc(in)==EOF&&!ferror(in);
    return fclose(in)==0&&complete&&decode_module((size_t)n);
}

bool read_module_from_memory(const unsigned char *bytes,size_t length){
    if(!bytes||length<44||length>sizeof buf) return false;
    memcpy(buf,bytes,length);
    return decode_module(length);
}

#ifdef SUNLESS_CLI
const unsigned char *cli_module_image(size_t *length){
    *length=(size_t)end+32;
    return buf;
}
#endif

static bool decode_module(size_t length){
    if(length<44||length>sizeof buf) return false;
    int n=(int)length;
    // The embedded driver and the compiled module share the same VM.
    // Discard all type flags and operands from the previous module.
    if(nfn){
        memset(data,0,sizeof data);
        memset(functions,0,sizeof functions);
        memset(operands,0,sizeof operands);
        memset(patterns,0,sizeof patterns);
    }
    ntypes=FirstUser;
    cursor=0;end=n-32;ok=true;
    unsigned char digest[32];
    if(!SHA256(buf,(size_t)end,digest)||memcmp(digest,buf+end,32)) return false;
    int magic=get();
    slb4=magic==0x34424c53;
    effects=slb4||magic==0x33424c53;
    extended=effects||magic==0x32424c53;
    if(!extended&&magic!=0x31424c53) return false;
    used=0;
    nfn=get(); nc=get();
    if(nfn<1||nfn>OPS||nc<1||nc>CODEMAX) return false;
    if(extended&&!read_types()) return false;
    int offset=0;
    for(int i=0;i<nfn;i++){
        Function *f=functions+i;
        if(!read_string(f->name,NAMECAP)||!specialized_name(f->name)) return false;
        f->start=i?functions[i-1].stop:0;
        f->stop=get(); f->params=get(); f->reads=get(); f->count=get(); f->out=get();
        if(effects){
            int mask=get();
            if(mask<0||mask>(slb4?7:1)) return false;
            f->fx=(unsigned)mask;
        }
        if(f->reads<0||f->params<f->reads||f->count<f->params||f->count>LOCALS) return false;
        for(int j=0;j<f->count;j++){
            int t=get();
            if(t<Int||t>=(extended?ntypes:Unit+1)) return false;
            f->types[j]=(unsigned char)t;
        }
        for(int j=f->reads;j<f->params;j++){
            if(offset>(int)sizeof names-NAMECAP) return false;
            f->edits[j]=names+offset;
            if(!getname(names+offset)) return false;
            offset+=(int)strlen(names+offset)+1;
        }
    }
    for(int i=0;i<nc;i++){
        code[i].code=get(); code[i].arg=get(); code[i].line=get(); code[i].col=get();
        if(extended&&!read_extra(i)) return false;
    }
    return ok&&cursor==end;
}
