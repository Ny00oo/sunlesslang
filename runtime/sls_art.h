// Private to one parser or worker. Patterns borrow the immutable source.
// Linked buckets provide stable z order without a second RGBA canvas.
enum { ART_PATTERNS=64, ART_LAYERS=256 };
typedef struct {
    const char *name,*cells;
    unsigned name_len;
    int w,h;
} Pattern;
typedef struct {
    uint16_t start,last,next;
    uint8_t opacity,frame;
} ArtRecord;
typedef struct {
    uint8_t colors[128][4],defined[128];
    Pattern patterns[ART_PATTERNS];
    unsigned count,z,opacity;
    uint16_t head[ART_LAYERS],tail[ART_LAYERS];
    ArtRecord records[SLS_OP_LIMIT+1];
    int replay,drawn,loop_set;
} Art;

static int art_key(unsigned char k){
    return (k>='A'&&k<='Z') || (k>='a'&&k<='z') || (k>='0'&&k<='9');
}

static int art_token(Reader *r,const char **token){
    spaces(r);
    size_t start=r->pos;
    while(r->pos<r->end && r->s[r->pos]!=' ' && r->s[r->pos]!='\t') r->pos++;
    *token=r->s+start;
    return (int)(r->pos-start);
}

static int art_color(Reader *r,Art *art,uint8_t c[4]){
    spaces(r);
    if(r->end-r->pos==1){
        unsigned char k=(unsigned char)r->s[r->pos];
        if(!art_key(k) || !art->defined[k]) return 0;
        memcpy(c,art->colors[k],4);
        return 1;
    }
    return color(r,c);
}

static Pattern *art_find(Art *a,const char *name,unsigned len){
    for(unsigned i=0;i<a->count;i++){
        Pattern *p=&a->patterns[i];
        if(p->name_len==len && !memcmp(name,p->name,len)) return p;
    }
    return NULL;
}

static int art_cells(Art *a,Pattern *p,const char *s,int n,int single){
    int w=0;
    p->cells=s;
    p->h=1;
    for(int i=0;i<n;i++){
        unsigned char k=(unsigned char)s[i];
        if(k=='/'){
            if(single || !w || (p->w && w!=p->w) || p->h==SLS_SIDE_LIMIT) return 0;
            p->w=w;
            p->h++;
            w=0;
        }else{
            if(k!='.' && (!art_key(k) || !a->defined[k])) return 0;
            if(++w>SLS_SIDE_LIMIT) return 0;
        }
    }
    if(!w || (p->w && w!=p->w)) return 0;
    p->w=w;
    return 1;
}

static const char *art_define(Reader r,Art *a){
    const char *name,*cells;
    int n=art_token(&r,&name);
    if(n<1 || n>32 || a->count==ART_PATTERNS || art_find(a,name,n))
        return "invalid or duplicate template";
    for(int i=0;i<n;i++) if(!art_key(name[i]) && name[i]!='_') return "invalid template name";
    Pattern *p=&a->patterns[a->count++];
    p->name=name;
    p->name_len=(unsigned)n;
    int len=art_token(&r,&cells);
    if(r.pos!=r.end || !art_cells(a,p,cells,len,0)) return "invalid template cells";
    return NULL;
}

static const char *art_stamp(Reader r,Art *a,SlsImage *im,int row){
    Pattern line={0},*p=&line;
    const char *token;
    if(!row){
        int n=art_token(&r,&token);
        p=art_find(a,token,n);
        if(!p) return "unknown template";
    }
    int x,y;
    if(!number(&r,&x) || !number(&r,&y)) return "expected destination";
    if(row){
        if(r.pos==r.end || (r.s[r.pos]!=' ' && r.s[r.pos]!='\t')) return "expected pixel row";
        int n=art_token(&r,&token);
        if(!art_cells(a,p,token,n,1)) return "invalid pixel row";
    }
    // Output size, clockwise degrees, source mirror bits, source rectangle.
    int v[]={p->w,p->h,0,0,0,0,p->w,p->h};
    int args=0;
    while(r.pos<r.end){
        if(row || args==8 || !number(&r,&v[args++])) return "invalid stamp arguments";
    }
    if(args!=0 && args!=2 && args!=4 && args!=8) return "incomplete stamp";
    int w=v[0],h=v[1],rot=v[2],flip=v[3],sx=v[4],sy=v[5],sw=v[6],sh=v[7];
    if(!w || !h || x+w>(int)im->width || y+h>(int)im->height ||
       !sw || !sh || sx+sw>p->w || sy+sh>p->h || rot>270 || rot%90 || flip>3)
        return "invalid stamp bounds or transform";
    unsigned cost=(unsigned)w*h;
    if(cost>SLS_WORK_LIMIT-im->work) return "work limit";
    im->work+=cost;
    if(!im->rgba || !a->opacity) return NULL;
    int first=(int)im->first_row,end=im->end_row?(int)im->end_row:(int)im->height;
    int swap=rot==90 || rot==270;
    for(int j=first>y?first-y:0;j<h && y+j<end;j++){
        for(int i=0;i<w;i++){
            int u=i*(swap?sh:sw)/w,t=j*(swap?sw:sh)/h;
            int col=swap?t:u,srcrow=swap?u:t;
            if(rot==180 || rot==270) col=sw-1-col;
            if(rot==90 || rot==180) srcrow=sh-1-srcrow;
            if(flip&1) col=sw-1-col;
            if(flip&2) srcrow=sh-1-srcrow;
            unsigned char k=(unsigned char)p->cells[(srcrow+sy)*(p->w+1)+col+sx];
            if(k=='.') continue;
            uint8_t c[4];
            memcpy(c,a->colors[k],4);
            c[3]=(uint8_t)((c[3]*a->opacity+127)/255);
            paint(im,x+i,y+j,c);
        }
    }
    return NULL;
}
