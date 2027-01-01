// Private, VM-lifetime SLM1 files. No host paths or filesystem operations.
// Mesh records match std.console.resources.Mesh, 10 little-endian words.
static struct {char name[65]; unsigned char *data; int faces,handle;} models[SLOTS];
static int model_count;

static void clear_models(void){
    while(model_count){
        int i=--model_count;
        used-=models[i].faces*40;
        free(models[i].data);
        memset(&models[i],0,sizeof models[i]);
    }
}

static int model_index(const char *name){
    size_t n=strlen(name);
    if(n<5||n>64||strcmp(name+n-4,".slm")||
       strspn(name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=n-4) return -2;
    for(int i=0;i<model_count;i++) if(!strcmp(models[i].name,name)) return i;
    return -1;
}

static void slm_word(unsigned char **out,int32_t value){
    if(!*out) return;
    for(int i=0;i<4;i++) *(*out)++=(unsigned char)((uint32_t)value>>(8*i));
}

static bool slm_number(const char **cursor,int32_t *value){
    const char *p=*cursor;
    if(*p!=' ') return false;
    while(*p==' ') p++;
    bool negative=*p=='-';
    if(negative) p++;
    if(*p<'0'||*p>'9') return false;
    int64_t n=0;
    for(int digits=0;*p>='0'&&*p<='9';digits++){
        if(digits>=10) return false;
        n=n*10+(*p++-'0');
    }
    if(negative) n=-n;
    if(n<INT32_MIN||n>INT32_MAX) return false;
    *cursor=p;*value=(int32_t)n;
    return true;
}

static int slm_parse(const char *p,unsigned char *out){
    if(strncmp(p,"SLM1 ",5)) return 0;
    p+=5;
    int faces=0;
    for(;;){
        if(watch_poll()) return 0;
        bool box=!strncmp(p,"box ",4);
        if(!box&&strncmp(p,"tri ",4)) return 0;
        p+=3;
        int32_t a[10];
        int n=box?7:10;
        for(int i=0;i<n;i++) if(!slm_number(&p,a+i)) return 0;
        if(a[n-1]<0||a[n-1]>0xffffff) return 0;
        faces+=box?12:1;
        if(faces>MAX_FACES) return 0;
        if(box){
            // Opposite corners, outward-facing triangles.
            static const unsigned char idx[]={0,2,3,0,3,1,4,5,7,4,7,6,
                0,4,6,0,6,2,1,3,7,1,7,5,0,1,5,0,5,4,2,6,7,2,7,3};
            for(int j=0;j<3;j++) if(a[j]>=a[j+3]) return 0;
            for(int i=0;i<36;i++){
                for(int j=0;j<3;j++) slm_word(&out,a[j+((idx[i]&(1<<j))?3:0)]);
                if(i%3==2) slm_word(&out,a[6]);
            }
        }else for(int i=0;i<n;i++) slm_word(&out,a[i]);
        if(!*p) return faces;
        if(*p++!=';') return 0;
        while(*p==' ') p++;
    }
}

static bool define_model(const char *name,const char *source){
    if(model_count==SLOTS||model_index(name)!=-1) return false;
    int faces=slm_parse(source,NULL);
    if(!faces||!make_room(faces*40)||watch_native_many((uint64_t)faces)) return false;
    unsigned char *data=malloc((size_t)faces*40);
    if(!data) return false;
    if(slm_parse(source,data)!=faces){free(data);return false;}
    strcpy(models[model_count].name,name);
    models[model_count].data=data;
    models[model_count++].faces=faces;
    used+=faces*40;
    pf_memory(used,stream.cached);
    return true;
}
