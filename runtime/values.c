#include "watchdog.h"
#include "values.h"
#include <errno.h>
#if defined(_WIN32) || defined(SUNLESS_X11)
#include "winhost.h"
#endif
#include <inttypes.h>
#include <limits.h>
#include <math.h>

size_t heap_limit=32*1024*1024;
static size_t live,created,freed,peak,sliced,views;
#ifdef SUNLESS_CLI
void cli_reset_stats(void){
    if(!live) created=freed=peak=sliced=views=0;
    cli_reset_files();
}
#endif
/* Charged only by the owner. Workers never touch guest allocation state. */
bool vm_reserve(size_t bytes){
    if(live>heap_limit||bytes>heap_limit-live) return false;
    live+=bytes;
    if(live>peak) peak=live;
    return true;
}
void vm_unreserve(size_t bytes){live-=bytes;}

static Object *allocate(int count,size_t bytes){
    size_t total=sizeof(Object)+(size_t)count*sizeof(Value)+bytes;
    if(total>heap_limit-live) return NULL;
    Object *obj=calloc(1,total);
    if(obj){
        obj->refs=1; obj->bytes=total; obj->count=count;
        live+=total;created++;
        if(live>peak) peak=live;
    }
    return obj;
}
void profile_resources_json(void){
    fprintf(stderr,"\"memory\":{\"peak_bytes\":%zu,\"slice_bytes\":%zu,\"views\":%zu,"
            "\"allocations\":%zu,\"releases\":%zu,\"live_bytes\":%zu},",
            peak,sliced,views,created,freed,live);
    profile_files_json();
}
void audit(void){
    if(getenv("SUNLESS_PROFILE")) profile_file_reads();
    if(getenv("SUNLESS_PROFILE"))
        fprintf(stderr,"peak_bytes=%zu slice_bytes=%zu views=%zu\n",peak,sliced,views);
    if(getenv("SUNLESS_AUDIT"))
        fprintf(stderr,"allocations=%zu releases=%zu live_bytes=%zu\n",created,freed,live);
}
static bool heap(Type t){return t==Text||t>=FirstUser;}
Value hold(Value v){
    if(heap(v.type)) v.obj->refs++;
    return v;
}
static Reader reader_state(Value v){
    Reader r;
    memcpy(&r,v.obj+1,sizeof r);
    return r;
}
const Object *last_io_error;
char last_io_path[4096];
static void remember_io(Object *error,const char *path){
    last_io_error=error;
    snprintf(last_io_path,sizeof last_io_path,"%s",path);
}
void drop(Value v){
    if(heap(v.type)&&!--v.obj->refs){
        if(last_io_error==v.obj) last_io_error=NULL;
        if(data[v.type].reader){
            Reader r=reader_state(v);
            reader_close(&r);
        }
        for(int i=v.obj->count-1;i>=0;i--) drop(v.obj->values[i]);
        live-=v.obj->bytes;freed++;free(v.obj);
    }
}
void replace(Value *slot,Value v){drop(*slot);*slot=v;}
void clear(Value *v){replace(v,(Value){0});}
static char *bytes(Object *o){return (char *)(o+1);}
// A view has three managed slots: original Bytes, absolute offset, length.
// Even a nested view holds the root directly, never a chain of parent views.
static uint64_t span_size(Value v){
    return data[v.type].view?v.obj->values[2].u:v.obj->bytes-sizeof(Object);
}
static const unsigned char *span_start(Value v){
    if(!data[v.type].view) return (const unsigned char*)bytes(v.obj);
    Value *parts=v.obj->values;
    return (const unsigned char*)bytes(parts[0].obj)+parts[1].u;
}
#if defined(SUNLESS_X11) || (defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY))
bool audio_load(int slot,Value buffer){
    return win_load(slot,span_start(buffer),span_size(buffer));
}

int ray_call(const char *op,const Value *args,int count){
    int a[5]={0};
    const char *art=NULL;
    if(count>5) return -1;
    for(int i=0;i<count;i++){
        if(args[i].type==Text) art=bytes(args[i].obj);
        else a[i]=(int)args[i].i;
    }
    return win_ray(op,a,art);
}

// The API table verifies the unique signatures before execution. The caller
// retains all arguments until the synchronous GDI operation has completed.
bool draw_unit(const HostApi *api,const Value *p){
    int count=api->count;
    switch(api->id){
    case API_console_draw_TriUV:
    case API_console_draw_QuadUV:{
        int args[21];
        if(count!=19&&count!=24) return false;
        for(int i=0;i<count-3;i++) args[i]=(int)p[i].i;
        WinImage img={p[count-3].u,p[count-2].u,span_start(p[count-1]),span_size(p[count-1])};
        return win_uv(args,count==19?3:4,img);
    }
    case API_console_draw_EndShadow3D:
    case API_console_draw_BeginShadow3D:
    case API_console_draw_PointLight3D:
    case API_console_draw_Begin3D:
    case API_console_draw_Tri3D:
    case API_console_draw_Quad3D:{
        int args[13];
        if(count>13) return false;
        for(int i=0;i<count;i++) args[i]=(int)p[i].i;
        return win_draw3d(args,count);
    }
    case API_console_draw_Camera: return win_camera(p[0].i,p[1].i);
    case API_console_draw_Circle: return win_circle(p[0].i,p[1].i,p[2].i,p[3].i);
    case API_console_draw_Glyph: return win_glyph(p[0].i,p[1].i,p[2].i,p[3].i);
    case API_console_draw_Label: return win_label(p[0].i,p[1].i,p[2].i,bytes(p[3].obj));
    case API_console_draw_Line: return win_line(p[0].i,p[1].i,p[2].i,p[3].i,p[4].i);
    case API_console_draw_HudRect: return win_hud_rect(p[0].i,p[1].i,p[2].i,p[3].i,p[4].i);
    case API_console_gfx_Rect: return win_rect(p[0].i,p[1].i,p[2].i,p[3].i,p[4].i);
    case API_console_draw_Sprite:
        return win_sprite(p[0].i,p[1].i,p[2].i,p[3].i,p[4].u,p[5].u,
                          span_start(p[6]),span_size(p[6]));
    case API_console_draw_Region:
    case API_console_draw_Tilemap:{
        WinImage img={p[8].u,p[9].u,span_start(p[10]),span_size(p[10])};
        if(api->id==API_console_draw_Region)
            return win_region(p[0].i,p[1].i,p[2].i,p[3].i,p[4].i,p[5].i,p[6].i,p[7].i,img);
        return win_tilemap(p[0].i,p[1].i,p[2].i,p[3].i,p[4].i,p[5].i,
                           p[6].i,p[7].i,img,span_start(p[11]),span_size(p[11]));
    }
    default: return false;
    }
}
#endif

static bool text(Value *v,const char *s){
    size_t n=strlen(s)+1;
    Object *o=allocate(0,n);
    if(!o) return false;
    memcpy(bytes(o),s,n);
    *v=(Value){.type=Text,.obj=o};
    return true;
}
static bool scalar(const char *s,Type type,Value *v){
    Value x={.type=type};
    if(type==Bool){
        x.i=!strcmp(s,"true");
        if(!x.i&&strcmp(s,"false")) return false;
    }else if(type==Unit){
        if(strcmp(s,"unit")) return false;
    }else if(floating(type)){
        char *end;
        if(!*s||strspn(s,"-0123456789.eE+")!=strlen(s)) return false;
        x.real=type==Real?strtof(s,&end):strtod(s,&end);
        if(*end||!isfinite(x.real)) return false;
    }else if(type==Int||type==U64){
        const char *digits=s+(*s=='-');
        if(!*digits||strspn(digits,"0123456789")!=strlen(digits)||(digits[0]=='0'&&digits[1])) return false;
        errno=0;
        if(type==U64){
            x.u=strtoull(s,NULL,10);
            if(*s=='-'||errno) return false;
        }else{
            x.i=strtoll(s,NULL,10);
            if(errno||x.i<INT32_MIN||x.i>INT32_MAX) return false;
        }
    }else return false;
    *v=x;return true;
}
bool argument(const char *s,Type type,Value *v){
    if(type==Text) return valid_utf8(s)&&text(v,s);
    if(!data[type].record) return scalar(s,type,v);
    Arm *r=data[type].arms;
    Object *o=allocate(r->count,0);
    if(!o) return false;
    *v=(Value){.type=type,.obj=o};
    for(int j=0;j<r->count;j++){
        size_t n=strcspn(s,",");
        if(n>=128||!n||(s[n]==',')!=(j+1<r->count)) return false;
        char buf[128];memcpy(buf,s,n);buf[n]=0;
        if(!scalar(buf,r->types[j],o->values+j)) return false;
        s+=n+(s[n]==',');
    }
    return !*s;
}
void display(Value v){
    if(v.type==U64) printf("%" PRIu64,v.u);
    else if(v.type==Int) printf("%" PRId64,v.i);
    else if(v.type==Bool) printf("%s",v.i?"true":"false");
    else if(v.type==Unit) printf("null");
    else if(floating(v.type)){
        if(isnan(v.real)) printf("\"NaN\"");
        else if(isinf(v.real)) printf(v.real<0?"\"-Infinity\"":"\"Infinity\"");
        else printf(v.type==Real?"%.9g":"%.17g",v.real);
    }else if(data[v.type].binary||data[v.type].view){
        const unsigned char *p=span_start(v);
        printf("{\"hex\":\"");
        for(size_t i=0;i<span_size(v);i++) printf("%02x",p[i]);
        printf("\"}");
    }
    else if(data[v.type].reader) printf("\"<FileReader>\"");
    else if(data[v.type].element){
        putchar('[');
        for(int i=0;i<v.obj->count;i++){
            if(i) putchar(',');
            display(v.obj->values[i]);
        }
        putchar(']');
    }
    else if(v.type==Text) quote(bytes(v.obj),(int)strlen(bytes(v.obj)));
    else{
        Data *d=data+v.type;
        Arm *a=d->arms+v.obj->tag;
        if(d->record) putchar('{');else printf("{\"tag\":\"%s\",\"values\":[",a->name);
        for(int i=0;i<v.obj->count;i++){
            if(i) putchar(',');
            if(d->record) printf("\"%s\":",a->field[i]);
            display(v.obj->values[i]);
        }
        if(!d->record) putchar(']');
        putchar('}');
    }
}
// -1 propagates cancellation without turning it into an inequality.
static int equal(Value x,Value y,unsigned *visited){
    if((++*visited&1023u)==0&&watch_poll()) return -1;
    if(floating(x.type)) return x.real==y.real;
    if(data[x.type].binary||data[x.type].view){
        size_t n=span_size(x);
        if(n!=span_size(y)) return 0;
        for(size_t offset=0;offset<n;offset+=WATCH_CHUNK){
            if(offset&&watch_poll()) return -1;
            size_t len=n-offset>WATCH_CHUNK?WATCH_CHUNK:n-offset;
            if(memcmp(span_start(x)+offset,span_start(y)+offset,len)) return 0;
        }
        return 1;
    }
    if(data[x.type].reader) return x.obj==y.obj;
    if(x.type==Text) return !strcmp(bytes(x.obj),bytes(y.obj));
    if(x.type==U64) return x.u==y.u;
    if(!heap(x.type)) return x.i==y.i;
    if(x.obj->count!=y.obj->count||x.obj->tag!=y.obj->tag) return false;
    for(int i=0;i<x.obj->count;i++){
        int same=equal(x.obj->values[i],y.obj->values[i],visited);
        if(same!=1) return same;
    }
    return true;
}
static bool pack(const Operand *d,Value *args,Value *out){
    Arm *arm=data[d->out].arms+d->slot;
    Object *o=allocate(arm->count,0);
    if(!o) return false;
    o->tag=d->slot;
    if(d->op==VWITH){
        for(int i=0;i<arm->count;i++) o->values[i]=hold(args[0].obj->values[i]);
    }
    for(int i=d->op==VWITH;i<d->n;i++)
        replace(o->values+(d->op==VTAG?i:d->field[i]),hold(args[i]));
    out->obj=o;return true;
}
#define REAL_OP(T) do { T x=(T)args[0].real,y=n==2?(T)args[1].real:0; \
    if(op==ADD) v.real=x+y; else if(op==SUB) v.real=x-y; \
    else if(op==MUL) v.real=x*y; else if(op==DIV) v.real=x/y; \
    else if(op==NEG) v.real=-x; else if(op==LT) v.i=x<y; \
    else if(op==LE) v.i=x<=y; else if(op==GT) v.i=x>y; \
    else if(op==GE) v.i=x>=y; else if(isnan(x)||isnan(y)) v.real=NAN; \
    else if(x==0&&y==0) v.real=op==MIN?(signbit(x)?x:y):(signbit(x)?y:x); \
    else v.real=op==MIN?fmin(x,y):fmax(x,y); } while(0)

// The live prefix owns its values. Capacity is derived from the accounted bytes.
// Even a verified module can LOAD another reference, so detach shared storage.
static bool append_value(Value *args,Value *out){
    Object *old=args[0].obj;
    size_t n=(size_t)old->count;
    size_t capacity=(old->bytes-sizeof(Object))/sizeof(Value);
    const size_t limit=(heap_limit-sizeof(Object))/sizeof(Value);
    if(n>=INT_MAX||n>=limit||n>capacity) return false;
    if(n==capacity) capacity=n==0?4:n>limit/2?limit:n*2;
    Object *obj=old;
    if(old->refs!=1){
        obj=allocate(0,capacity*sizeof(Value));
        if(!obj) return false;
        for(size_t i=0;i<n;i++) obj->values[i]=hold(old->values[i]);
        obj->count=(int)n;
        out->obj=obj;
    }else{
        size_t prior=old->bytes,total=sizeof(Object)+capacity*sizeof(Value);
        if(total>heap_limit-(live-prior)) return false;
        if(total!=prior){
            obj=realloc(old,total);
            if(!obj) return false;
            obj->bytes=total;
            live=live-prior+total;
            if(live>peak) peak=live;
        }
        out->obj=obj;
        args[0]=(Value){0}; // Transfer ownership even when realloc moved the block.
    }
    obj->values[n]=hold(args[1]);
    obj->count++;
    return true;
}

static bool list_op(int op,Value *args,Value *out){
    if(op==VLIST){
        out->obj=allocate(0,0);
        return out->obj!=NULL;
    }
    if(op==VAPPEND) return append_value(args,out);
    Object *list=args[0].obj;
    uint64_t count=(uint64_t)list->count;
    if(op==VLENGTH){out->u=count;return true;}
    bool valid=true;
    if(op==VAT) valid=args[1].u<count;
    else for(int i=0;i<list->count;i++){
        if(i&&!(i&1023)&&watch_poll()) return false;
        if(list->values[i].u>255){valid=false;break;}
    }
    Object *option=allocate(valid?1:0,0);
    if(!option) return false;
    out->obj=option;
    if(!valid){option->tag=1;return true;}
    if(op==VAT) option->values[0]=hold(list->values[args[1].u]);
    else{
        Object *buffer=allocate(0,(size_t)count);
        if(!buffer){drop(*out);return false;}
        unsigned char *dst=(unsigned char *)bytes(buffer);
        option->values[0]=(Value){.type=data[out->type].arms[0].types[0],.obj=buffer};
        for(int i=0;i<list->count;i++){
            if(i&&!(i&1023)&&watch_poll()){drop(*out);return false;}
            dst[i]=(unsigned char)list->values[i].u;
        }
    }
    return true;
}

const char *value_error;
bool evaluate(int id,Value *stack,int *sp){
    value_error="SL-R005 allocation limit";
    const Operand *d=operands+id;
    int op=d->op,n=d->n;
    Value *args=stack+(*sp-n),v={.type=(Type)d->out};
    if(op>=VLIST&&op<=VBYTES){
        if(!list_op(op,args,&v)) return false;
    }else if(op==VNUM){
        if(v.type==U64) v.u=d->bits;
        else if(v.type==Real){
            float x;
            uint32_t bits=(uint32_t)d->bits;
            memcpy(&x,&bits,4);v.real=x;
        }else memcpy(&v.real,&d->bits,8);
    }else if(op==VTEXT){
        if(!text(&v,d->text)) return false;
    }else if(op==VMAKE||op==VWITH||op==VTAG){
        if(!pack(d,args,&v)) return false;
    }else if(op==VGET) v=hold(args[0].obj->values[d->slot]);
    else if(op==VLEN) v.u=span_size(args[0])-(args[0].type==Text?1:0);
    else if(op==EQ||op==NE){
        unsigned visited=0;
        int same=equal(args[0],args[1],&visited);
        if(same<0) return false;
        v.i=same!=(op==NE);
    }
    else if(args[0].type==U64){
        uint64_t x=args[0].u,y=args[1].u;
        if(!y&&(op==DIV||op==REM)){value_error="SL-R002 division by zero";return false;}
        if((op==ADD&&x>UINT64_MAX-y)||(op==SUB&&x<y)||(op==MUL&&y&&x>UINT64_MAX/y)){
            value_error="SL-R001 U64 overflow";return false;
        }
        if(op==LT) v.i=x<y;
        else if(op==LE) v.i=x<=y;
        else if(op==GT) v.i=x>y;
        else if(op==GE) v.i=x>=y;
        else if(op==ADD) v.u=x+y;
        else if(op==SUB) v.u=x-y;
        else if(op==MUL) v.u=x*y;
        else if(op==DIV) v.u=x/y;
        else if(op==REM) v.u=x%y;
        else if(op==MIN) v.u=x<y?x:y;
        else v.u=x>y?x:y;
    }
    else if(args[0].type==Real) REAL_OP(float);
    else REAL_OP(double);
    while(n--) drop(stack[--*sp]);
    stack[(*sp)++]=v;
    return true;
}

// Reserve both possible result payloads before the irreversible host call.
bool write_text(Value *slot,Type result){
    Object *r=allocate(1,0);
    if(!r) return false;
    Object *e=allocate(1,0);
    if(!e){drop((Value){.type=result,.obj=r});return false;}
    Value error={.type=data[result].arms[1].types[0],.obj=e};
    const char *s=bytes(slot->obj);
    size_t n=strlen(s);
    errno=0;
#ifdef _WIN32
    bool ok=win_console(s,n);
#else
    bool ok=fwrite(s,1,n,stdout)==n&&fflush(stdout)==0&&!ferror(stdout);
#endif
    if(ok){
        r->values[0]=(Value){.type=Unit};
        drop(error);
    }else{
        e->values[0]=(Value){.type=Int,.i=errno?errno:EIO};
        r->tag=1;
        r->values[0]=error;
        remember_io(e,"stdout");
        clearerr(stdout);
    }
    replace(slot,(Value){.type=result,.obj=r});
    return true;
}

// A failed realloc leaves both the previous allocation and accounting intact.
// No view or other reference exists until the read has finished.
unsigned char *resize_file_bytes(Value *buffer,Type type,size_t length){
    Object *old=buffer->obj;
    if(!data[type].binary||(old&&(old->refs!=1||buffer->type!=type))) return NULL;
    size_t prior=old?old->bytes:0;
    if(length>heap_limit-sizeof(Object)) return NULL;
    size_t total=sizeof(Object)+length;
    if(total>heap_limit-(live-prior)) return NULL;
    Object *obj=realloc(old,total);
    if(!obj) return NULL;
    if(!prior) created++;
    *obj=(Object){.refs=1,.bytes=total};
    live=live-prior+total;
    if(live>peak) peak=live;
    *buffer=(Value){.type=type,.obj=obj};
    return (unsigned char*)bytes(obj);
}

typedef struct {Value list;size_t used;} Names;

static int accept_name(void *context,const char *name){
    Names *names=context;
    size_t n=strlen(name)+1;
    if(names->list.obj->count>=65536||n>8388608-names->used) return EFBIG;
    Value args[2]={names->list,{0}},next={.type=names->list.type};
    if(!text(args+1,name)) return ENOMEM;
    bool ok=append_value(args,&next);
    drop(args[1]);
    if(!ok) return ENOMEM;
    names->list=next;
    names->used+=n;
    return 0;
}

static int compare_names(const void *a,const void *b){
    return strcmp(bytes(((const Value *)a)->obj),bytes(((const Value *)b)->obj));
}

bool directory_call(Value *args,Type result){
    Object *r=allocate(1,0);
    if(!r) return false;
    Value out={.type=result,.obj=r};
    Type payload=data[result].arms[0].types[0];
    int err=0;
    if(payload==Text){
        if(args[0].u>=(uint64_t)args[1].obj->count) err=ERANGE;
        else r->values[0]=hold(args[1].obj->values[args[0].u]);
    }else{
        Names names={{.type=payload,.obj=allocate(0,0)},0};
        if(!names.list.obj){drop(out);return false;}
        err=list_directory(bytes(args[0].obj),accept_name,&names);
        if(err) drop(names.list);
        else{
            Object *list=names.list.obj;
            qsort(list->values,(size_t)list->count,sizeof(Value),compare_names);
            r->values[0]=names.list;
        }
    }
    if(err){
        Object *io=allocate(1,0);
        if(!io){drop(out);return false;}
        io->values[0]=(Value){.type=Int,.i=err};
        r->tag=1;
        remember_io(io,payload==Text?"NameAt":bytes(args[0].obj));
        r->values[0]=(Value){.type=data[result].arms[1].types[0],.obj=io};
    }
    if(payload==Text) drop(args[1]);
    replace(args,out);
    return true;
}

bool read_file(Value *args,Type result,bool range){
    Object *r=allocate(1,0);
    if(!r) return false;
    Value out={.type=result,.obj=r};
    FileRead request={.range=range,.offset=range?args[1].u:0,.count=range?args[2].u:args[1].u};
    int err=read_asset(bytes(args[0].obj),request,data[result].arms[0].types[0],r->values);
    if(err){
        Object *io=allocate(1,0);
        if(!io){drop(out);return false;}
        io->values[0]=(Value){.type=Int,.i=err};
        r->tag=1;
        remember_io(io,bytes(args[0].obj));
        r->values[0]=(Value){.type=data[result].arms[1].types[0],.obj=io};
    }
    replace(args,out);
    return true;
}

bool reader_call(int op,Value *args,Type result){
    Object *obj=allocate(1,0);
    if(!obj) return false;
    Value answer={.type=result,.obj=obj};
    Type payload=data[result].arms[0].types[0];
    Value *slot=obj->values;
    int err=0;
    Reader r;
    if(op==FILE_OPEN){
        err=reader_open(bytes(args[0].obj),&r);
        if(!err){
            Object *handle=allocate(0,sizeof r);
            if(!handle){reader_close(&r);err=ENOMEM;}
            else{
                memcpy(handle+1,&r,sizeof r);
                *slot=(Value){.type=payload,.obj=handle};
            }
        }
    }else if(op==FILE_SIZE){
        r=reader_state(args[0]);
        err=reader_check(&r);
        if(!err) *slot=(Value){.type=U64,.u=r.size};
    }else{
        r=reader_state(args[2]);
        err=reader_at(&r,args[0].u,args[1].u,payload,slot);
    }
    if(err){
        Object *io=allocate(1,0);
        if(!io){drop(answer);return false;}
        io->values[0]=(Value){.type=Int,.i=err};
        obj->tag=1;
        remember_io(io,op==FILE_OPEN?bytes(args[0].obj):"FileReader");
        *slot=(Value){.type=data[result].arms[1].types[0],.obj=io};
    }
    if(op==FILE_READ_AT) drop(args[2]);
    replace(args,answer);
    return true;
}

// Stack order follows the standard signature: offset, optional count, buffer.
// Validate the range in U64 before narrowing any index to a host pointer.
bool byte_operation(int op,Type result,Value *stack,int *sp){
    bool view=op==VIEW_OPEN||op==VIEW_SUB;
    int n=(view||op==BYTE_SLICE)?3:2;
    Value *args=stack+*sp-n;
    Value source=args[n-1];
    uint64_t size=span_size(source),offset=args[0].u;
    if(op==VIEW_AT) op=BYTE_AT;
    if(op==VIEW_U32LE) op=BYTE_U32LE;
    if(op==VIEW_U32BE) op=BYTE_U32BE;
    static const unsigned widths[]={1,0,2,2,4,4,8,8};
    _Static_assert(sizeof widths/sizeof widths[0]==BYTE_U64BE-BYTE_AT+1,"byte widths");
    uint64_t count=n==3?args[1].u:widths[op-BYTE_AT];
    bool valid=offset<=size&&count<=size-offset;
    Object *option=allocate(valid?1:0,0);
    if(!option) return false;
    Value out={.type=result,.obj=option};
    option->tag=valid?0:1;
    if(valid){
        const unsigned char *p=span_start(source)+(size_t)offset;
        Value *v=option->values;
        if(view){
            Object *part=allocate(3,0);
            if(!part){drop(out);return false;}
            bool sub=data[source.type].view;
            uint64_t base=sub?source.obj->values[1].u:0;
            part->values[0]=hold(sub?source.obj->values[0]:source);
            part->values[1]=(Value){.type=U64,.u=base+offset};
            part->values[2]=(Value){.type=U64,.u=count};
            *v=(Value){.type=data[result].arms[0].types[0],.obj=part};
            views++;
        }else if(op==BYTE_SLICE){
            sliced+=count;
            Object *part=allocate(0,(size_t)count);
            if(!part){drop(out);return false;}
            if(count) memcpy(bytes(part),p,(size_t)count);
            *v=(Value){.type=args[n-1].type,.obj=part};
        }else{
            bool big=op==BYTE_U16BE||op==BYTE_U32BE||op==BYTE_U64BE;
            uint64_t x=0;
            for(unsigned i=0;i<count;i++) x=(x<<8)|p[big?i:count-1-i];
            *v=(Value){.type=U64,.u=x};
        }
    }
    while(n--) drop(stack[--*sp]);
    stack[(*sp)++]=out;
    return true;
}

bool write_file(Value *args,Type result,bool scores){
    Object *r=allocate(1,0);
    if(!r) return false;
    Value answer={.type=result,.obj=r};
    Object *e=allocate(1,0);
    if(!e){drop(answer);return false;}
    Value error={.type=data[result].arms[1].types[0],.obj=e};
    const char *path=bytes(args[0].obj);
    const unsigned char *buf=span_start(args[1]);
    size_t n=span_size(args[1]);
    int err=EACCES;
    if(!scores) err=write_asset(path,buf,n);
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK)
    else if(!strcmp(path,"highscore.dat")&&read_allowed()&&write_allowed())
        err=win_score(buf,n);
#endif
    if(err){
        e->values[0]=(Value){.type=Int,.i=err};
        remember_io(e,path);
        r->tag=1;r->values[0]=error;
    }else{
        drop(error);
        r->values[0]=(Value){.type=Unit};
    }
    drop(args[1]);
    replace(args,answer);
    return true;
}
