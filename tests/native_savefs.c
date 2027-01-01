#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../native/files.h"
#include "../native/settings.h"
#include "../native/center.h"

typedef struct {
    Byte *bytes;
    unsigned step,fail,tear;
    bool unreadable;
} RamDisk;

static bool block(void *ctx,unsigned op,U32 sector,Byte *buf){
    RamDisk *ram=ctx;
    assert(sector<VOLUME);
    Byte *p=ram->bytes+sector*SECTOR;
    if(op==READ_BLOCK){
        if(ram->unreadable) return false;
        memcpy(buf,p,SECTOR);
        return true;
    }
    assert(op==SYNC_BLOCK || (op==WRITE_BLOCK && sector));
    if(++ram->step==ram->fail){
        if(op==WRITE_BLOCK) memcpy(p,buf,ram->tear);
        return false;
    }
    if(op==WRITE_BLOCK) memcpy(p,buf,SECTOR);
    return true;
}
static void format(RamDisk *ram){
    for(unsigned i=0;i<4;i++){
        Directory d={.magic=SAVE_MAGIC,.scope=i,.generation=1};
        d.check=fingerprint(2166136261u,(Byte *)&d,508);
        memcpy(ram->bytes+(1+2*i*SLOT)*SECTOR,&d,SECTOR);
    }
}
static void verify(Store s,const char *name,const Byte *wanted,unsigned n){
    Byte out[2048];
    U32 got;
    assert(load_file(s,s.profile,s.app,name,out,sizeof out,&got)==FS_OK);
    assert(got==n && !memcmp(out,wanted,n));
}
static void interruptions(void){
    RamDisk ram={.bytes=calloc(VOLUME,SECTOR)};
    assert(ram.bytes);
    format(&ram);
    Store s={block,&ram,0,0};
    Byte a[530],b[1033],c[711];
    memset(a,17,sizeof a); memset(b,31,sizeof b); memset(c,71,sizeof c);
    assert(!change_file(s,0,0,"a",a,sizeof a,CREATE_ONLY));
    assert(!change_file(s,0,0,"b",b,sizeof b,CREATE_ONLY));
    Byte saved[5*SECTOR];
    Byte *target=ram.bytes+(1+SLOT)*SECTOR;
    memcpy(saved,target,sizeof saved);
    /* Four payload sectors, flush, directory, flush. Model every torn prefix. */
    for(unsigned step=1;step<=7;step++){
        for(unsigned n=0;n<=SECTOR;n++){
            memcpy(target,saved,sizeof saved);
            ram.step=0; ram.fail=step; ram.tear=n;
            assert(change_file(s,0,0,"a",c,sizeof c,REPLACE_FILE)==MEDIA);
            Byte got[2048];
            U32 len;
            assert(!load_file(s,0,0,"a",got,sizeof got,&len));
            bool old=len==sizeof a && !memcmp(got,a,len);
            bool updated=len==sizeof c && !memcmp(got,c,len);
            assert(old || updated);
            if(step<6) assert(old);
            if(step==7) assert(updated);
            verify(s,"b",b,sizeof b);
        }
    }
    ram.fail=0;
    assert(!change_file(s,0,0,"a",NULL,0,REMOVE_FILE));
    verify(s,"b",b,sizeof b);
    U32 n;
    assert(load_file(s,0,0,"a",a,sizeof a,&n)==MISSING);
    /* Latest payload lost. Fall back, then reject two broken copies. */
    ram.bytes[2*SECTOR]^=1;
    verify(s,"a",c,sizeof c);
    target[SECTOR]^=1;
    assert(change_file(s,0,0,"b",a,1,REPLACE_FILE)==DAMAGED);
    ram.unreadable=true;
    assert(load_file(s,0,0,"b",a,1,&n)==MEDIA);
    free(ram.bytes);
}
static void files_test(void){
    RamDisk ram={.bytes=calloc(VOLUME,SECTOR)};
    assert(ram.bytes);
    format(&ram);
    Store s={block,&ram,0,0};
    Files f={0};
    file_refresh(&f,s);
#define KEY(k) file_event(&f,s,(InputEvent){.kind=DOWN,.key=(k)},0,0)
#define CLICK(x,y) file_event(&f,s,(InputEvent){.kind=POINTER,.pressed=1},FM_X+(x),FM_Y+(y))
    CLICK(20,195);
    KEY(52);KEY(KEY_ENTER);
    assert(f.error==DENIED && !ram.step);
    KEY(14);KEY(30);KEY(KEY_ENTER);
    for(int i=0;i<300;i++) KEY(30);
    assert(f.len==FM_TEXT);
    KEY(KEY_LEFT);KEY(14);KEY(48);
    CLICK(250,198);
    assert(f.dir.count==1 && f.dir.bytes==FM_TEXT);
    KEY(KEY_ENTER);
    assert(f.text[FM_TEXT-2]=='B' && f.text[FM_TEXT-1]=='A');
    KEY(KEY_ESC);
    CLICK(310,195);
    assert(f.mode==FM_DELETE);
    KEY(KEY_ESC);
    assert(f.dir.count==1);
    Byte buf[1033];
    for(unsigned i=0;i<sizeof buf;i++) buf[i]=(Byte)i;
    assert(!change_file(s,0,0,"B",buf,sizeof buf,CREATE_ONLY));
    assert(!change_file(s,0,0,"C",buf,93,CREATE_ONLY));
    assert(copy_file(s,1,0,"A","D")==DENIED);
    assert(rename_file(s,0,0,"A","../D")==DENIED);
    assert(copy_file(s,0,0,"B","C")==EXISTS);
    assert(rename_file(s,0,0,"B","C")==EXISTS);
    assert(!copy_file(s,0,0,"B","D"));
    verify(s,"D",buf,sizeof buf);
    for(unsigned step=1;step<=7;step++){
        ram.step=0;ram.fail=step;ram.tear=17;
        assert(rename_file(s,0,0,"B","E")==MEDIA);
        verify(s,"B",buf,sizeof buf);
        verify(s,"C",buf,93);
        verify(s,"D",buf,sizeof buf);
    }
    /* At the final flush a complete, readable new generation may already exist. */
    ram.step=0;ram.fail=8;
    assert(rename_file(s,0,0,"B","E")==MEDIA);
    ram.fail=0;
    verify(s,"E",buf,sizeof buf);
    verify(s,"D",buf,sizeof buf);
    file_refresh(&f,s);
    CLICK(20,53);KEY(KEY_ENTER);
    assert(f.error==FULL && f.mode==FM_LIST);
    file_refresh(&f,(Store){0});
    assert(f.error==MEDIA && !f.dir.count);
    free(ram.bytes);
#undef CLICK
#undef KEY
}
static void settings_test(void){
    RamDisk ram={.bytes=calloc(VOLUME,SECTOR)};
    assert(ram.bytes);
    format(&ram);
    Store user={block,&ram,0,0},s={block,&ram,0,1};
    Settings p;
    settings_load(&p,s);
    assert(!p.error && !p.invalid && prefs_valid(p.current) && !ram.step);
    assert(settings_save(&p,user)==DENIED && !ram.step);
    assert(!change_file(user,0,0,"DESKTOP.CFG",(Byte *)"ABC",3,CREATE_ONLY));
    for(unsigned i=0;i<PREF_COUNT;i++){
        p.open=true;
        settings_event(&p,s,(InputEvent){.kind=POINTER,.pressed=1},
                       PREF_X+230,PREF_Y+PREF_TOP+i*PREF_ROW+4);
        assert(p.row==i && p.current.v[i]==1);
    }
    settings_event(&p,s,(InputEvent){.kind=POINTER,.pressed=1},PREF_X+220,PREF_Y+195);
    assert(!p.open && !p.error);
    settings_load(&p,s);
    for(unsigned i=0;i<PREF_COUNT;i++) assert(p.current.v[i]==1);
    verify(user,"DESKTOP.CFG",(Byte *)"ABC",3);
    p.open=true;
    settings_event(&p,s,(InputEvent){.kind=DOWN,.key=19},0,0);
    assert(!p.current.v[WALL]);
    settings_event(&p,s,(InputEvent){.kind=DOWN,.key=KEY_ESC},0,0);
    assert(!p.open && p.current.v[WALL]==1);
    p.open=true;
    p.current.v[WALL]=2;
    ram.fail=ram.step+1;
    settings_event(&p,s,(InputEvent){.kind=DOWN,.key=KEY_ENTER},0,0);
    assert(p.error==MEDIA && p.open && p.saved.v[WALL]==1);
    settings_load(&p,s);
    assert(!p.error && p.current.v[WALL]==1);
    ram.fail=0;
    for(unsigned i=0;i<PREF_COUNT;i++){
        p.current.v[i]=pref_choices(i);
        assert(settings_save(&p,s)==DENIED);
        p.current=p.saved;
    }
    Byte raw[11]={'S','D','P',1,3};
    for(unsigned i=0;i<=sizeof raw;i++){
        assert(!change_file(s,0,1,"DESKTOP.CFG",raw,i,REPLACE_FILE));
        settings_load(&p,s);
        assert(p.invalid && settings_save(&p,s)==DENIED);
        verify(s,"DESKTOP.CFG",raw,i);
    }
    raw[3]=2;raw[4]=0;
    assert(!change_file(s,0,1,"DESKTOP.CFG",raw,10,REPLACE_FILE));
    settings_load(&p,s);
    assert(p.invalid && settings_save(&p,s)==DENIED);
    settings_load(&p,(Store){0});
    assert(p.error==MEDIA && prefs_valid(p.current));
    free(ram.bytes);
}
static unsigned fake_module(const Byte *src,unsigned n,bool verify_only,U32 *result){
    if(n!=1 || !src[0]) return 1;
    *result=verify_only?0:src[0];
    return 0;
}
static void center_test(void){
    RamDisk ram={.bytes=calloc(VOLUME,SECTOR)};
    assert(ram.bytes);
    format(&ram);
    Store user={block,&ram,0,0},store={block,&ram,0,1};
    Center c={0};
    Workspace w={0};
    const Byte demo[]={7};
    center_open(&c,store);
#define AC_KEY(k) center_event(&c,&w,store,(InputEvent){.kind=DOWN,.key=(k)},0,0,demo,1,fake_module)
#define AC_CLICK(x,y) center_event(&c,&w,store,(InputEvent){.kind=POINTER,.pressed=1},AC_X+(x),AC_Y+(y),demo,1,fake_module)
    AC_CLICK(32,AC_TOP+23);
    AC_CLICK(50,190);
    assert(!c.open && wm_active(&w)==1);
    center_open(&c,store);
    AC_KEY(KEY_TAB);AC_KEY(32);AC_KEY(KEY_ESC);
    assert(!c.pending && w.count==1);
    AC_KEY(32);AC_KEY(KEY_ENTER);
    assert(!w.count);
    AC_CLICK(32,AC_TOP+22*5+5);
    AC_KEY(KEY_ENTER);
    assert(c.status==AC_NO_SOURCE && !ram.step);
    c.incoming=1;c.source[0]=42;
    AC_CLICK(60,190);
    assert(c.pending==AC_INSTALL && !ram.step);
    AC_CLICK(280,190);
    assert(!c.pending && !ram.step);
    AC_KEY(KEY_ENTER);AC_KEY(KEY_ENTER);
    assert(c.bytes[1]==1 && c.status==AC_DONE);
    U32 n=0;
    Byte b;
    assert(load_file(user,0,0,"LOCAL.SLB",&b,1,&n)==MISSING);
    c.source[0]=0;
    unsigned before=ram.step;
    AC_KEY(22);AC_KEY(KEY_ENTER);
    assert(c.status==AC_REJECTED && ram.step==before);
    c.source[0]=12;
    ram.fail=ram.step+1;
    AC_KEY(22);AC_KEY(KEY_ENTER);
    assert(c.status==AC_DISK);
    ram.fail=0;
    AC_KEY(KEY_ENTER);
    assert(c.result==42 && c.status==AC_RESULT);
    AC_KEY(22);AC_KEY(KEY_ENTER);AC_KEY(KEY_ENTER);
    assert(c.result==12);
    AC_KEY(32);AC_KEY(KEY_ENTER);
    assert(!c.bytes[1] && c.status==AC_DONE);
    center_open(&c,(Store){0});
    assert(c.status==AC_DISK);
    free(ram.bytes);
#undef AC_KEY
#undef AC_CLICK
}
static void preview_test(void){
    RamDisk ram={.bytes=calloc(VOLUME,SECTOR)};
    assert(ram.bytes);
    format(&ram);
    Store store={block,&ram,0,0};
    Files f={0};
    Byte padding[511]={0};
    Byte picture[32]={'S','L','A','S',1,2,0,0,16,0,0,0,1,0,0,0,
                      'R','G','B','A',1,0,0,0,1,0,0,0,255,1,2,255};
    assert(!change_file(store,0,0,"A.TXT",padding,511,CREATE_ONLY));
    assert(!change_file(store,0,0,"B.SLAS",picture,32,CREATE_ONLY));
    file_refresh(&f,store);
    unsigned writes=ram.step;
    file_event(&f,store,(InputEvent){.kind=POINTER,.pressed=1},FM_X+300,FM_Y+55);
    assert(f.mode==FM_VIEW && f.view.pixels[36*VIEW_W+64]==0xff0102);
    file_event(&f,store,(InputEvent){.kind=DOWN,.key=32},0,0);
    assert(f.mode==FM_VIEW && ram.step==writes);
    file_event(&f,store,(InputEvent){.kind=DOWN,.key=KEY_ENTER},0,0);
    assert(f.mode==FM_LIST && ram.step==writes);
    for(unsigned i=0;i<32;i++){
        assert(!change_file(store,0,0,"B.SLAS",picture,i,REPLACE_FILE));
        assert(view_file(&f.view,store,1)==DENIED);
    }
    picture[23]=255;
    assert(!change_file(store,0,0,"B.SLAS",picture,32,REPLACE_FILE));
    assert(view_file(&f.view,store,1)==DENIED);
    assert(!change_file(store,0,0,"C.WAV",padding,511,CREATE_ONLY));
    assert(view_file(&f.view,store,2)==DENIED);
    assert(view_file(&f.view,(Store){block,&ram,0,1},0)==DENIED);
    free(ram.bytes);
}
#include "../native/utilities.h"

static void utilities_test(void){
    RamDisk ram={.bytes=calloc(VOLUME,SECTOR)};
    assert(ram.bytes);
    format(&ram);
    Store s={block,&ram,0,0};
    Utilities u;
    tools_open(&u,s);
    for(int i=0;i<500;i++) note_key(&u,30);
    assert(u.len==439 && !u.note[439]);
    note_key(&u,KEY_LEFT);note_key(&u,0xd3);
    assert(u.len==438);
    ram.unreadable=true;
    tools_save(&u,s);
    assert(u.changed[NOTES] && u.status[NOTES]==MEDIA);
    ram.unreadable=false;
    tools_save(&u,s);
    assert(!u.changed[NOTES]);
    InputEvent click={.kind=POINTER,.pressed=1};
    tools_event(&u,s,click,FM_X+250,FM_Y+10,false,false);
    assert(u.tab==PAINT);
    tools_event(&u,s,click,FM_X+12,FM_Y+36,false,false);
    tools_event(&u,s,(InputEvent){.kind=POINTER},FM_X+267,FM_Y+36,false,false);
    for(int i=0;i<32;i++) assert(u.art[28+i*4]==0x6c);
    tools_event(&u,s,(InputEvent){.kind=DOWN,.key=44},0,0,true,false);
    assert(!u.undo && u.art[28]==0x10 && u.art[28+31*4]==0x10);
    paint_dot(&u,31,17);
    tools_save(&u,s);
    tools_open(&u,s);
    assert(u.len==438 && u.art[ART_BYTES-4]==0x6c);
    assert(!change_file(s,0,0,"NOTES.TXT",(const Byte *)"abc",3,REPLACE_FILE));
    tools_open(&u,s);
    tools_event(&u,s,(InputEvent){.kind=DOWN,.key=30},0,0,false,false);
    assert(u.status[NOTES]==DENIED && !u.changed[NOTES]);
    Calculator c={0};
    for(const char *p="N2.5*4+1=";*p;p++) calculate(&c,*p);
    assert(c.value==-9000);
    for(const char *p="/0=";*p;p++) calculate(&c,*p);
    assert(c.error==1);
    for(const char *p="C999999+1=";*p;p++) calculate(&c,*p);
    assert(c.error==2);
    free(ram.bytes);
}
int main(void){
    utilities_test();
    files_test();
    center_test();
    preview_test();
    settings_test();
    RamDisk ram={.bytes=calloc(VOLUME,SECTOR)};
    assert(ram.bytes);
    format(&ram);
    Store s={block,&ram,0,0},other={block,&ram,1,0},app={block,&ram,0,1};
    Byte *data=malloc(QUOTA);
    assert(data);
    memset(data,35,QUOTA);
    assert(!change_file(s,0,0,"level.dat",data,9,CREATE_ONLY));
    unsigned before=ram.step;
    const char *invalid[]={"","..","/a","../a","a/b","C:\\bad","a\\..","01234567890123456789012345678901"};
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;i++)
        assert(change_file(s,0,0,invalid[i],data,9,CREATE_ONLY)==DENIED);
    assert(change_file(s,1,0,"level.dat",data,1,CREATE_ONLY)==DENIED);
    assert(change_file(s,0,1,"level.dat",data,1,CREATE_ONLY)==DENIED);
    assert(change_file(s,0,0,"level.dat",data,1,CREATE_ONLY)==EXISTS);
    assert(change_file(s,0,0,"b",data,QUOTA+1,CREATE_ONLY)==FULL);
    assert(change_file(s,0,0,"b",data,QUOTA-8,CREATE_ONLY)==FULL);
    assert(ram.step==before);
    verify(s,"level.dat",data,9);
    U32 len;
    assert(load_file(other,1,0,"level.dat",data,9,&len)==MISSING);
    assert(load_file(app,0,1,"level.dat",data,9,&len)==MISSING);
    assert(load_file(s,0,1,"level.dat",data,9,&len)==DENIED);
    assert(!change_file(other,1,0,"level.dat",data,2,CREATE_ONLY));
    assert(!change_file(app,0,1,"level.dat",data,3,CREATE_ONLY));
    assert(!change_file(s,0,0,"b",data,QUOTA-9,CREATE_ONLY));
    assert(change_file(s,0,0,"level.dat",data,10,REPLACE_FILE)==FULL);
    verify(other,"level.dat",data,2); verify(app,"level.dat",data,3);
    assert(!change_file(s,0,0,"b",NULL,0,REMOVE_FILE));
    assert(!change_file(s,0,0,"level.dat",data,QUOTA,REPLACE_FILE));
    memset(data,0,QUOTA);
    assert(!load_file(s,0,0,"level.dat",data,QUOTA,&len) && len==QUOTA);
    for(unsigned i=0;i<QUOTA;i++) assert(data[i]==35);
    free(data);free(ram.bytes);
    interruptions();
    puts("SaveFS isolation, quota, 3591 interruption cases and recovery OK");
}
