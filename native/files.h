#pragma once
#include "savefs.h"
#include "input.h"
#include "preview.h"

enum { FM_CLOSED, FM_LIST, FM_NEW, FM_RENAME, FM_COPY, FM_DELETE, FM_EDIT, FM_WRITE, FM_VIEW };
enum { FM_X=25, FM_Y=40, FM_W=350, FM_H=218, FM_TEXT=240 };
typedef struct {
    Directory dir;
    unsigned mode,row,len,caret;
    Result error;
    char name[32],text[FM_TEXT+1];
    bool dirty;
    Preview view;
} Files;

static inline void file_refresh(Files *f,Store s){
    U32 base;
    f->mode=FM_LIST;
    f->error=s.io?mount_store(s,0,0,&f->dir,&base):MEDIA;
    if(f->error) f->dir=(Directory){0};
    if(f->row>=f->dir.count) f->row=f->dir.count?f->dir.count-1:0;
    f->dirty=true;
}
static inline char file_char(unsigned k){
    static const char keys[]="  1234567890-   QWERTYUIOP    ASDFGHJKL     ZXCVBNM .";
    if(k==KEY_SPACE) return ' ';
    if(k>=sizeof(keys)-1 || keys[k]==' ') return 0;
    return keys[k];
}
static inline void file_action(Files *f,Store s,unsigned op){
    if(f->error==DAMAGED || f->error==MEDIA) return;
    if(op!=FM_NEW && !f->dir.count) return;
    f->error=FS_OK;
    f->caret=f->len=0;
    f->name[0]=0;
    f->text[0]=0;
    if(op==FM_EDIT){
        Entry *e=&f->dir.files[f->row];
        U32 n=0;
        f->error=load_file(s,0,0,e->name,(Byte *)f->text,FM_TEXT,&n);
        if(f->error) return;
        f->text[n]=0;
        for(unsigned i=0;i<n;i++)
            if(!((f->text[i]>='A' && f->text[i]<='Z') ||
                 (f->text[i]>='0' && f->text[i]<='9') || f->text[i]==' ' ||
                 f->text[i]=='-' || f->text[i]=='.')){
                f->error=DENIED;return;
            }
        f->caret=f->len=n;
    }
    f->mode=op;
}
static inline void file_confirm(Files *f,Store s){
    unsigned op=f->mode;
    const Entry *e=&f->dir.files[f->row];
    if(op==FM_NEW || op==FM_COPY || op==FM_RENAME){
        if(!filename(f->name)){f->error=DENIED;return;}
        unsigned from=op==FM_NEW?DATA_TXT:data_type(e->name),to=data_type(f->name);
        if(from!=to && (from>=DATA_JSON || to>=DATA_JSON)){f->error=DENIED;return;}
        for(unsigned i=0;i<f->dir.count;i++)
            if(same_name(f->name,f->dir.files[i].name)){f->error=EXISTS;return;}
        if(op==FM_NEW){
            f->mode=FM_WRITE;f->caret=f->len=0;f->error=FS_OK;
            return;
        }
    }
    Result r;
    if(op==FM_DELETE) r=change_file(s,0,0,e->name,NULL,0,REMOVE_FILE);
    else if(op==FM_RENAME) r=rename_file(s,0,0,e->name,f->name);
    else if(op==FM_COPY) r=copy_file(s,0,0,e->name,f->name);
    else if(op==FM_EDIT) r=change_file(s,0,0,e->name,(Byte *)f->text,f->len,REPLACE_FILE);
    else r=change_file(s,0,0,f->name,(Byte *)f->text,f->len,CREATE_ONLY);
    if(!r && (op==FM_COPY || op==FM_WRITE)) f->row=f->dir.count;
    file_refresh(f,s);
    if(!f->error) f->error=r;
}
/* Only a fresh Enter or a click on the confirmation button commits a change. */
static inline void file_event(Files *f,Store s,InputEvent e,int x,int y){
    bool click=e.kind==POINTER && (e.pressed&1);
    if(!click && e.kind!=DOWN && e.kind!=RESET) return;
    unsigned k=e.kind==DOWN?(unsigned)e.key:0;
    x-=FM_X;y-=FM_Y;
    f->dirty=true;
    if(k==KEY_ESC || e.kind==RESET || (click && x>=315 && x<FM_W && y>=0 && y<25)){
        if(f->mode==FM_LIST) f->mode=FM_CLOSED;
        else file_refresh(f,s);
        return;
    }
    bool enter=k==KEY_ENTER || k==KEY_PAD_ENTER;
    if(f->mode==FM_VIEW){
        if(enter || (click && y>=181 && y<210)) file_refresh(f,s);
        return;
    }
    if(f->mode==FM_LIST){
        if(k==47 || (click && x>=272 && x<340 && y>=35 && y<35+16*(int)f->dir.count)){
            if(click) f->row=(y-35)/16;
            if(f->dir.count){
                f->error=view_file(&f->view,s,f->row);
                if(!f->error) f->mode=FM_VIEW;
            }
            return;
        }
        if(k==66){file_refresh(f,s);return;}
        if(k==0xc8 && f->row) f->row--;
        if(k==0xd0 && f->row+1<f->dir.count) f->row++;
        if(click && x>=10 && x<340 && y>=35 && y<35+16*(int)f->dir.count)
            f->row=(y-35)/16;
        if(click && y>=187 && y<210 && x>=10 && x<340)
            k=(unsigned[]){49,KEY_ENTER,19,46,32}[(x-10)/66];
        if(enter || k==KEY_ENTER){
            if(f->dir.count && data_type(f->dir.files[f->row].name)>=DATA_JSON){
                f->error=view_file(&f->view,s,f->row);
                if(!f->error) f->mode=FM_VIEW;
            }else file_action(f,s,FM_EDIT);
        }
        if(k==49) file_action(f,s,FM_NEW);
        if(k==19) file_action(f,s,FM_RENAME);
        if(k==46) file_action(f,s,FM_COPY);
        if(k==32 || k==0xd3) file_action(f,s,FM_DELETE);
        return;
    }
    if(enter || (click && x>=225 && x<340 && y>=187 && y<210)){
        file_confirm(f,s);return;
    }
    if(f->mode==FM_DELETE) return;
    bool body=f->mode==FM_EDIT || f->mode==FM_WRITE;
    char *buf=body?f->text:f->name;
    char c=file_char(k);
    if(k==KEY_LEFT && f->caret) f->caret--;
    if(k==KEY_RIGHT && f->caret<f->len) f->caret++;
    if((k==14 && f->caret) || (k==0xd3 && f->caret<f->len)){
        if(k==14) f->caret--;
        for(unsigned j=f->caret;j<f->len;j++) buf[j]=buf[j+1];
        f->len--;
    }
    if(c && (body || c!=' ') && f->len<(body?FM_TEXT:31)){
        for(unsigned j=f->len;j>f->caret;j--) buf[j]=buf[j-1];
        buf[f->caret++]=c;
        f->len++;
    }
    buf[f->len]=0;
    f->error=FS_OK;
}
