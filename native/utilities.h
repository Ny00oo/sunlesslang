#pragma once
#include "files.h"

enum { NOTES, CALCULATOR, PAINT, TOOL_COUNT };
enum { NOTE_LIMIT=439, GRID_W=32, GRID_H=18, CELLS=GRID_W*GRID_H, ART_BYTES=28+4*CELLS };
static const U32 inks[]={0x101932,0xf5ebdf,0xffcb83,0xeb797c,0xbd91ed,0x5984da,0x6ce1ca,0x3e6581};
typedef struct {
    int value,left,places;
    char op;
    bool entering,negative;
    unsigned error;
} Calculator;
typedef struct {
    bool open,dirty,confirm,drag,undo;
    unsigned tab,len,caret,x,y,ink;
    bool changed[TOOL_COUNT];
    Result status[TOOL_COUNT];
    Calculator calc;
    char note[NOTE_LIMIT+1];
    Byte art[ART_BYTES],previous[4*CELLS];
} Utilities;

/* Fixed point, scale 1000. All products fit in signed 64 bits. */
static inline void calculate(Calculator *c,char key){
    if(key=='C'){*c=(Calculator){0};return;}
    if(c->error || !key) return;
    if((key>='0' && key<='9') || key=='.'){
        if(!c->entering){
            c->value=0;c->places=0;c->entering=true;
        }
        if(key=='.'){if(!c->places) c->places=1;return;}
        int digit=key-'0';
        if(c->negative) digit=-digit;
        if(!c->places){
            if(c->value>=100000000 || c->value<=-100000000){c->error=2;return;}
            c->value=c->value*10+digit*1000;
        }else if(c->places<=3){
            c->value+=digit*(c->places==1?100:c->places==2?10:1);
            c->places++;
        }
        return;
    }
    if(key=='N'){
        if(!c->entering && c->op) c->value=0;
        c->value=-c->value;
        c->entering=true;
        c->negative=c->value<0 || (!c->value && !c->negative);
        return;
    }
    if(key!='+' && key!='-' && key!='*' && key!='/' && key!='=') return;
    if(c->op && c->entering){
        int64_t a=c->left,b=c->value;
        if(c->op=='/' && !b){c->error=1;return;}
        int64_t v=c->op=='+'?a+b:c->op=='-'?a-b:c->op=='*'?a*b/1000:a*1000/b;
        if(v>999999999 || v< -999999999){c->error=2;return;}
        c->value=(int)v;
    }
    c->left=c->value;
    c->op=key=='='?0:key;
    c->negative=c->entering=false;
    c->places=0;
}
static inline char calc_key(unsigned k,bool shift){
    if(k==9 && shift) return '*';
    if(k>=2 && k<=11) return "1234567890"[k-2];
    switch(k){
    case 13:case 78:return '+';
    case 12:case 74:return '-';
    case 55:case 45:return '*';
    case 53:case 181:return '/';
    case 52:return '.';
    case 49:return 'N';
    case 46:case 14:return 'C';
    case KEY_ENTER:case KEY_PAD_ENTER:return '=';
    default:return 0;
    }
}
static inline unsigned note_pos(const char *text,unsigned n){
    unsigned pos=0;
    for(unsigned i=0;i<n;i++) pos=text[i]=='\n'?(pos/44+1)*44:pos+1;
    return pos;
}
static inline unsigned note_seek(const Utilities *u,unsigned target){
    unsigned pos=0;
    for(unsigned i=0;i<u->len;i++){
        unsigned next=u->note[i]=='\n'?(pos/44+1)*44:pos+1;
        if(target<next) return i;
        pos=next;
    }
    return u->len;
}
static inline void note_key(Utilities *u,unsigned k){
    unsigned i=u->caret;
    if(k==KEY_LEFT && i){u->caret--;return;}
    if(k==KEY_RIGHT && i<u->len){u->caret++;return;}
    if(k==0xc8 || k==0xd0){
        unsigned pos=note_pos(u->note,i);
        u->caret=note_seek(u,k==0xd0?pos+44:pos>=44?pos-44:0);
        return;
    }
    char ch=k==KEY_ENTER?'\n':file_char(k);
    if((k==14 && i) || (k==0xd3 && i<u->len)){
        if(k==14) i--;
        for(unsigned j=i;j<u->len;j++) u->note[j]=u->note[j+1];
        u->len--;u->caret=i;
    }else if(ch && u->len<NOTE_LIMIT){
        for(unsigned j=u->len;j>i;j--) u->note[j]=u->note[j-1];
        u->note[i]=ch;
        if(note_pos(u->note,u->len+1)>NOTE_LIMIT){
            for(unsigned j=i;j<u->len;j++) u->note[j]=u->note[j+1];
            u->note[u->len]=0;
            return;
        }
        u->note[++u->len]=0;u->caret++;
    }else return;
    u->changed[NOTES]=true;
}
static inline void paint_dot(Utilities *u,unsigned x,unsigned y){
    Byte *rgba=u->art+28+4*(y*GRID_W+x);
    U32 color=inks[u->ink];
    rgba[0]=color>>16;rgba[1]=color>>8;rgba[2]=color;rgba[3]=255;
    u->changed[PAINT]=true;
}
static inline void paint_snapshot(Utilities *u){
    for(unsigned i=0;i<4*CELLS;i++) u->previous[i]=u->art[28+i];
    u->undo=true;
}
static inline void paint_line(Utilities *u,int x,int y){
    int dx=x-(int)u->x,dy=y-(int)u->y;
    int n=dx<0?-dx:dx,m=dy<0?-dy:dy;
    if(m>n) n=m;
    for(int i=1;i<=n;i++) paint_dot(u,(int)u->x+dx*i/n,(int)u->y+dy*i/n);
    u->x=x;u->y=y;
}
static inline void tools_open(Utilities *u,Store store){
    static const Byte header[28]={'S','L','A','S',1,2,0,0,12,9,0,0,'A','R','T','1','R','G','B','A',GRID_W,0,0,0,GRID_H,0,0,0};
    *u=(Utilities){.open=true,.dirty=true};
    U32 n=0;
    Result r=store.io?load_file(store,0,0,"NOTES.TXT",(Byte *)u->note,NOTE_LIMIT,&n):MEDIA;
    if(r==MISSING) r=FS_OK;
    for(unsigned i=0;i<n;i++){
        unsigned c=(Byte)u->note[i];
        if(!(c=='\n' || c==' ' || c=='-' || c=='.' || (c>='0' && c<='9') ||
             (c>='A' && c<='Z'))) r=DENIED;
    }
    if(note_pos(u->note,n)>NOTE_LIMIT) r=FULL;
    u->status[NOTES]=r;
    if(!r) u->len=u->caret=n;
    n=0;
    r=store.io?load_file(store,0,0,"PAINT.SLAS",u->art,ART_BYTES,&n):MEDIA;
    if(!r){
        if(n!=ART_BYTES || !view_word(u->art+12)) r=DENIED;
        for(unsigned i=0;i<28;i++) if((i<12 || i>=16) && header[i]!=u->art[i]) r=DENIED;
    }else if(r==MISSING){
        for(unsigned i=0;i<28;i++) u->art[i]=header[i];
        for(unsigned i=0;i<CELLS;i++) paint_dot(u,i%GRID_W,i/GRID_W);
        u->changed[PAINT]=false;
        r=FS_OK;
    }
    u->ink=6;u->status[PAINT]=r;
}
static inline void tools_save(Utilities *u,Store s){
    unsigned t=u->tab;
    if(t==CALCULATOR || !u->changed[t]) return;
    const char *name=t==NOTES?"NOTES.TXT":"PAINT.SLAS";
    const Byte *data=t==NOTES?(Byte *)u->note:u->art;
    unsigned n=t==NOTES?u->len:ART_BYTES;
    Result r=s.io?change_file(s,0,0,name,data,n,REPLACE_FILE):MEDIA;
    if(r==MISSING) r=change_file(s,0,0,name,data,n,CREATE_ONLY);
    u->status[t]=r;
    if(!r) u->changed[t]=false;
}

static const char pad[]="789/456*123-0.=+CN";
static inline void tools_event(Utilities *u,Store store,InputEvent e,int x,int y,bool ctrl,bool shift){
    x-=FM_X;y-=FM_Y;
    bool click=e.kind==POINTER && (e.pressed&1);
    if(e.kind==RESET || (e.released&1)) u->drag=false;
    if(e.kind!=DOWN && !click && !(u->drag && e.kind==POINTER)) return;
    unsigned k=e.kind==DOWN?e.key:0;
    u->dirty=true;
    if(u->confirm){
        if(k==21 || (click && x>=20 && x<180 && y>=95 && y<125)) u->open=false;
        if(k==KEY_ESC || (click && x>=180 && x<330 && y>=95 && y<125)) u->confirm=false;
        return;
    }
    if(click || k) u->drag=false;
    if(k==KEY_ESC || k==87 || (click && x>=316 && x<350 && y>=0 && y<27)){
        if(u->changed[NOTES] || u->changed[PAINT]) u->confirm=true;
        else u->open=false;
        return;
    }
    if(k==15 || (click && y>=0 && y<27 && x>=5 && x<305)){
        u->tab=k==15?(u->tab+(shift?2:1))%3:(unsigned)(x-5)/100;
        return;
    }
    unsigned t=u->tab;
    if(u->status[t] && !u->changed[t]) return;
    if(k==88 || (ctrl && k==31) || (click && y>=188 && y<215 && x>=245 && x<340)){
        tools_save(u,store);return;
    }
    if(ctrl && !(t==PAINT && k==44)) return;
    if(t==NOTES){
        if(click && x>=20 && x<328 && y>=54 && y<174)
            u->caret=note_seek(u,(y-54)/12*44+(x-20)/7);
        else if(k) note_key(u,k);
    }else if(t==CALCULATOR){
        char ch=calc_key(k,shift);
        if(click && x>=15 && x<335 && y>=70 && y<182){
            int col=(x-15)/64,row=(y-70)/28;
            ch=pad[col==4?16+row/2:row*4+col];
        }
        calculate(&u->calc,ch);
    }else if(k==22 || (ctrl && k==44)){
        if(u->undo){
            for(unsigned i=0;i<4*CELLS;i++) u->art[28+i]=u->previous[i];
            u->undo=false;u->changed[PAINT]=true;
        }
    }else if(k>=2 && k<=9) u->ink=k-2;
    else if(k==KEY_LEFT && u->x) u->x--;
    else if(k==KEY_RIGHT && u->x+1<GRID_W) u->x++;
    else if(k==0xc8 && u->y) u->y--;
    else if(k==0xd0 && u->y+1<GRID_H) u->y++;
    else if(k==KEY_SPACE || k==KEY_ENTER){
        paint_snapshot(u);paint_dot(u,u->x,u->y);
    }else if(click && x>=278 && x<342 && y>=36 && y<180){
        u->ink=(y-36)/36*2+(x-278)/32;
    }else if(e.kind==POINTER){
        if(x<12 || x>=268 || y<36 || y>=180){u->drag=false;return;}
        x=(x-12)/8;y=(y-36)/8;
        if(click){
            u->drag=true;paint_snapshot(u);u->x=x;u->y=y;paint_dot(u,x,y);
        }else if(u->drag) paint_line(u,x,y);
    }
}
