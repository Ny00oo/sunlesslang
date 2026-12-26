#include "vm.h"

// A merge requires identical stack types. A local is definitely available
// only if every incoming path supplies it. Keep tag exclusions for match.
typedef struct {
    int n;
    unsigned char slots[STACK];
    uint64_t live[LOCALS/64];
    unsigned excluded;
    bool queued;
} Signature;
static int queue[CODEMAX],tail;
static Signature *entry;
static bool ready(Signature *s,int i){return (s->live[i/64]>>(i%64))&1u;}
static void mark(Signature *s,int i,bool on){
    uint64_t bit=UINT64_C(1)<<(i%64);
    if(on) s->live[i/64]|=bit;
    else s->live[i/64]&=~bit;
}
static bool join(int pc,Signature *s,Function *f){
    if(pc<f->start||pc>=f->stop) return false;
    Signature *old=entry+pc;
    bool changed=false;
    if(old->n<0){
        *old=*s;
        old->queued=false;
        changed=true;
    }else{
        if(old->n!=s->n||memcmp(old->slots,s->slots,(size_t)s->n)) return false;
        for(int i=0;i<LOCALS/64;i++){
            uint64_t bits=old->live[i]&s->live[i];
            if(bits!=old->live[i]){old->live[i]=bits;changed=true;}
        }
        unsigned excluded=old->excluded&s->excluded;
        if(old->excluded!=excluded){old->excluded=excluded;changed=true;}
    }
    if(changed&&!old->queued){
        old->queued=true;
        queue[tail++]=pc;
    }
    return true;
}
static bool push(Signature *s,int t){
    if(s->n>=STACK) return false;
    s->slots[s->n++]=(unsigned char)t;
    return true;
}
static bool pop(Signature *s,int t){
    return s->n && s->slots[--s->n]==t;
}
// The frozen emitter uses opcode 31 for std.console.*. Only these exact
// SLB4 host signatures may use its scalar forms, never a generic text call.
static bool graphics_host(const Function *f,int out){
    int n;
    bool capture=!strcmp(f->name,"std.console.draw.SetMouseCapture");
    bool ray_text=false;
    bool audio_load=!strcmp(f->name,"std.console.audio.Load");
    if(out==Int&&!strcmp(f->name,"std.console.ray.Row")) {n=2;ray_text=true;}
    else if(out==Int&&!strcmp(f->name,"std.console.ray.Door")) n=2;
    else if(out==Int&&!strcmp(f->name,"std.console.ray.Free")) n=2;
    else if(out==Int&&!strcmp(f->name,"std.console.ray.Cos")) n=1;
    else if(out==Int&&!strcmp(f->name,"std.console.ray.Clear")) n=4;
    else if(out==Int&&!strcmp(f->name,"std.console.ray.Aim")) n=5;
    else if(out==Int&&!strcmp(f->name,"std.console.ray.View")) n=3;
    else if(out==Int&&!strcmp(f->name,"std.console.ray.Scope")) n=5;
    else if(out==Int&&!strcmp(f->name,"std.console.ray.Billboard")) {n=5;ray_text=true;}
    else if(out==Int&&!strcmp(f->name,"std.console.ray.Stamp")) {n=4;ray_text=true;}
    else if(out==Int&&!strcmp(f->name,"std.console.ray.Present")) n=1;
    else if(out==Int&&!strcmp(f->name,"std.console.gfx.Frame")) n=0;
    else if(out==Bool&&capture) n=1;
    else if(out==Int&&(!strcmp(f->name,"std.console.draw.MouseDeltaX")||
                       !strcmp(f->name,"std.console.draw.MouseDeltaY")||
                       !strcmp(f->name,"std.console.media.MouseX")||
                       !strcmp(f->name,"std.console.media.MouseY"))) n=0;
    else if(out==Bool&&(audio_load||!strcmp(f->name,"std.console.audio.Play"))) n=2;
    else if(out==Bool&&(!strcmp(f->name,"std.console.audio.StopMusic")||
                       !strcmp(f->name,"std.console.gfx.ToggleFullscreen"))) n=0;
    else if(out==Bool&&(!strcmp(f->name,"std.console.audio.Loop")||
                        !strcmp(f->name,"std.console.audio.MusicVolume")||
                        !strcmp(f->name,"std.console.audio.SfxVolume")||
                        !strcmp(f->name,"std.console.audio.Stop")||
                        !strcmp(f->name,"std.console.audio.Unload"))) n=1;
    else if(out==Bool&&!strcmp(f->name,"std.console.media.Button")) n=1;
    else if(out==Bool&&!strcmp(f->name,"std.console.media.Tone")) n=2;
    else if(out==Bool&&!strcmp(f->name,"std.console.gfx.Down")) n=1;
    else if(out==Unit&&!strcmp(f->name,"std.console.gfx.Rect")) n=5;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.PointLight3D")) n=6;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.BeginShadow3D")) n=5;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.EndShadow3D")) n=0;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Begin3D")) n=8;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.TriUV")) n=19;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.QuadUV")) n=24;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Tri3D")) n=10;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Quad3D")) n=13;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Circle")) n=4;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Line")) n=5;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Camera")) n=2;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.HudRect")) n=5;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Region")) n=11;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Tilemap")) n=12;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Label")) n=4;
    else if(out==Unit&&!strcmp(f->name,"std.console.draw.Sprite")) n=7;
    else return false;
    if(!slb4||f->fx!=FX_CONSOLE||f->out!=out||f->params!=n||
       f->reads!=n||f->count!=n||f->stop-f->start!=n+2) return false;
    for(int i=0;i<n;i++){
        Ins load=code[f->start+i];
        if(load.code!=(i?LOAD:MOVE)||load.arg!=i) return false;
        int t=f->types[i];
        if(n==19||n==24){
            if(i==n-1){
                if(t<FirstUser||!data[t].binary) return false;
            }else if(t!=(i>=n-3?U64:Int)) return false;
        }else if(capture){
            if(t!=Bool) return false;
        }else if((n==7&&i==6)||((n==11||n==12)&&i>=10)||(audio_load&&i==1)){
            if(t<FirstUser||!data[t].binary) return false;
        }else if(t!=((n==7&&i>=4)||((n==11||n==12)&&i>=8)?U64:(ray_text&&i==n-1)||(n==4&&i==3&&!strcmp(f->name,"std.console.draw.Label"))?Text:Int)) return false;
    }
    return code[f->stop-1].code==RET;
}

static bool flow(Function *f){
    Signature s={0};
    for(int i=0;i<(extended?f->params:f->count);i++) mark(&s,i,true);
    tail=0;
    if(!join(f->start,&s,f)) return false;
    while(tail){
        int pc=queue[--tail];
        entry[pc].queued=false;
        s=entry[pc];
        Ins in=code[pc];
        int op=in.code,a=in.arg;
        unsigned excluded=s.excluded;
        s.excluded=0;
        if(op>=BYTE_AT&&op<=VIEW_U32BE){
            if(!s.n) return false;
            Data *buffer=data+s.slots[--s.n];
            if(op>=VIEW_SUB?!buffer->view:!buffer->binary) return false;
            if((op==BYTE_SLICE||op==VIEW_OPEN||op==VIEW_SUB)&&!pop(&s,U64)) return false;
            if(!pop(&s,U64)||!push(&s,a)||!join(pc+1,&s,f)) return false;
            continue;
        }
        switch(op){
            case ICON: case BCON: case UCON:
                if(!push(&s,op==ICON?Int:op==BCON?Bool:Unit)) return false;
                break;
            case MOVE: case LOAD:
                if(!ready(&s,a)||!push(&s,f->types[a])) return false;
                if(op==MOVE) mark(&s,a,false);
                break;
            case STORE:
                if(!pop(&s,f->types[a])) return false;
                mark(&s,a,true);break;
            case VALUE:{
                const Operand *d=operands+a;
                for(int i=d->n-1;i>=0;i--) if(!pop(&s,d->input[i])) return false;
                if(!push(&s,d->out)) return false;
                break;
            }
            case FILE_OPEN:
                if(!pop(&s,Text)||!push(&s,a)) return false;
                break;
            case FILE_SIZE: case FILE_READ_AT:
                if(!s.n||!data[s.slots[--s.n]].reader) return false;
                if(op==FILE_READ_AT&&(!pop(&s,U64)||!pop(&s,U64))) return false;
                if(!push(&s,a)) return false;
                break;
            case READ_ALL: case READ_RANGE:
                if(op==READ_RANGE){
                    Type payload=data[a].arms[0].types[0];
                    if(payload==Text){
                        if(!s.n||data[s.slots[--s.n]].element!=Text||!pop(&s,U64)||!push(&s,a)) return false;
                        break;
                    }
                    if(data[payload].element==Text){
                        if(!pop(&s,Text)||!push(&s,a)) return false;
                        break;
                    }
                    if(!pop(&s,U64)) return false;
                }
                if(!pop(&s,U64)||!pop(&s,Text)||!push(&s,a)) return false;
                break;
            case WRITE_ALL:
                if(!s.n||!data[s.slots[--s.n]].binary||!pop(&s,Text)||!push(&s,a)) return false;
                break;
            case WRITE_TEXT:
                if(a>=Int&&a<=Unit){
                    for(int j=f->params-1;j>=0;j--) if(!pop(&s,f->types[j])) return false;
                }else if(!pop(&s,Text)) return false;
                if(!push(&s,a)) return false;
                break;
            case CLEAR: mark(&s,a,false);break;
            case ISTAG:{
                // Verify the canonical ISTAG/JZ pair as one branch.
                if(!s.n||s.n==STACK||s.slots[s.n-1]<FirstUser) return false;
                Data *d=data+s.slots[s.n-1];
                if(d->record||a>=d->count||(excluded&(1u<<a))) return false;
                unsigned all=(1u<<d->count)-1;
                s.excluded=excluded|(1u<<a);
                if(s.excluded==all||!join(code[pc+1].arg,&s,f)) return false;
                s.excluded=all^(1u<<a);
                if(!join(pc+2,&s,f)) return false;
                continue;
            }
            case UNPACK:{
                if(!s.n) return false;
                Data *d=&data[s.slots[--s.n]];
                Pattern b=patterns[a];
                if(d->record||b.index>=d->count||b.count!=d->arms[b.index].count||
                   excluded!=(((1u<<d->count)-1)^(1u<<b.index))) return false;
                for(int j=0;j<b.count;j++){
                    if(f->types[b.first+j]!=d->arms[b.index].types[j]) return false;
                    mark(&s,b.first+j,true);
                }
                break;
            }
            case TRYERR:case TRYOK:{
                if(!s.n||excluded!=(op==TRYOK?2u:1u)) return false;
                Data *d=&data[s.slots[s.n-1]];
                if(!d->result) return false;
                if(op==TRYERR&&(!data[f->out].result||data[f->out].arms[1].types[0]!=d->arms[1].types[0])) return false;
                s.slots[s.n-1]=op==TRYOK?d->arms[0].types[0]:(Type)f->out;
                break;
            }
            case NOT: case NEG:
                if(!s.n||s.slots[s.n-1]!=(op==NOT?Bool:Int)) return false;
                break;
            case JZ:
                if(!pop(&s,Bool)||!join(a,&s,f)) return false;
                break;
            case JMP: if(!join(a,&s,f)) return false; continue;
            case CALL:{
                Function *c=functions+a;
                for(int j=c->params-1;j>=0;j--) if(!pop(&s,c->types[j])) return false;
                if(!push(&s,c->out)) return false;
                for(int j=c->reads;j<c->params;j++) if(!push(&s,c->types[j])) return false;
                break;
            }
            case RET:
                if(!pop(&s,f->out)||s.n) return false;
                for(int j=f->reads;j<f->params;j++) if(!ready(&s,j)) return false;
                continue;
            default:{
                if(s.n<2) return false;
                int t=op==EQ||op==NE?s.slots[s.n-1]:Int;
                if(t>Unit||!pop(&s,t)||!pop(&s,t)||!push(&s,op>=EQ?Bool:Int)) return false;
            }
        }
        if(!join(pc+1,&s,f)) return false;
    }
    return true;
}
bool io_result(int t,int opcode){
    if(t<FirstUser||t>=ntypes) return false;
    Data *r=data+t;
    if(!r->result) return false;
    Type payload=r->arms[0].types[0];
    switch(opcode){
        case WRITE_ALL: case WRITE_TEXT: if(payload!=Unit) return false; break;
        case FILE_OPEN: if(!data[payload].reader) return false; break;
        case FILE_SIZE: if(payload!=U64) return false; break;
        case READ_RANGE:
            if(payload!=Text&&data[payload].element!=Text&&!data[payload].binary) return false;
            break;
        default: if(!data[payload].binary) return false;
    }
    Data *e=data+r->arms[1].types[0];
    Arm *a=e->arms;
    return e->record&&!strcmp(e->name,"IoError")&&a->count==1&&
           a->types[0]==Int&&!strcmp(a->field[0],"code");
}
bool verify(void){
    if(!nfn||functions[nfn-1].stop!=nc) return false;
    for(int i=0;i<nfn;i++){
        Function *f=functions+i;
        if(f->stop<=f->start||f->stop>nc||f->out<Int||f->out>=(extended?ntypes:Unit+1)) return false;
        if(data[f->out].view) return false;
        if(!strcmp(data[f->out].name,"Option<ByteView>")&&
           strcmp(f->name,"std.view.Open")&&strcmp(f->name,"std.view.Sub")) return false;
        for(int j=0;j<f->count;j++){
            Data *slot=data+f->types[j];
            if(!strcmp(slot->name,"Option<ByteView>")||(slot->view&&j>=f->reads&&j<f->params)) return false;
        }
        for(int j=0;j<i;j++) if(!strcmp(f->name,functions[j].name)) return false;
        for(int j=f->reads;j<f->params;j++)
            for(int k=f->reads;k<j;k++) if(!strcmp(f->edits[k],f->edits[j])) return false;
        for(int p=f->start;p<f->stop;p++){
            Ins x=code[p];
            int a=x.arg;
            if(x.code<0||x.code>=(extended?OPCODES:VALUE)||x.line<=0||x.col<=0) return false;
            if(x.code>=BYTE_AT&&x.code<=VIEW_U32BE){
                if(!slb4||a<FirstUser||a>=ntypes||strncmp(data[a].name,"Option<",7)) return false;
                Type inner=data[a].arms[0].types[0];
                if(x.code==VIEW_OPEN||x.code==VIEW_SUB){
                    if(!data[inner].view) return false;
                }else if(x.code==BYTE_SLICE?!data[inner].binary:inner!=U64) return false;
                continue;
            }
            switch(x.code){
                case ICON: break;
                case BCON: if(a!=0&&a!=1) return false; break;
                case VALUE: if(a!=p||!validate_operand(operands+p)) return false; break;
                case UNPACK:{
                    Pattern b=patterns[p];
                    if(a!=p||b.index<0||b.index>=MEMBERS||b.count<0||b.count>MEMBERS||
                       b.first<f->params||b.first>f->count-b.count) return false;
                    break;
                }
                case ISTAG: if(a<0||a>=MEMBERS||p+1>=f->stop||code[p+1].code!=JZ) return false; break;
                case MOVE: case CLEAR: case LOAD: case STORE:
                    if(a<0||a>=f->count) return false;
                    if((x.code==MOVE||x.code==STORE)&&data[f->types[a]].view) return false;
                    break;
                case FILE_OPEN: case FILE_SIZE: case FILE_READ_AT:
                case READ_ALL: case READ_RANGE:
                    if(!slb4||!(f->fx&FX_READ)||!io_result(a,x.code)) return false;
                    break;
                case WRITE_ALL:
                    if(!slb4||!(f->fx&FX_WRITE)||!io_result(a,x.code)) return false;
                    break;
                case WRITE_TEXT:
                    if(!effects||!(f->fx&FX_CONSOLE)) return false;
                    if(a>=Int&&a<=Unit){
                        if(!graphics_host(f,a)) return false;
                    }else if(!io_result(a,x.code)) return false;
                    break;
                case CALL:
                    if(a<0||a>=nfn||(functions[a].fx&~f->fx)) return false;
                    break;
                case JZ: case JMP:
                    if(a<f->start||a>=f->stop||(a>f->start&&code[a-1].code==ISTAG)) return false;
                    break;
                default: if(a) return false;
            }
        }
    }
    entry=calloc((size_t)nc,sizeof *entry);
    if(!entry) return false;
    for(int i=0;i<nc;i++) entry[i].n=-1;
    bool ok=true;
    for(int i=0;i<nfn&&ok;i++) ok=flow(functions+i);
    free(entry);
    return ok;
}
