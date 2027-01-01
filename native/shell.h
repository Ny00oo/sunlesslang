#pragma once
/* One glyph per built-in app, shared by launcher and pinned dock. */
static void shell_icon(FrameSurface s,int x,int y,int id,U32 ink){
    if(id==0){
        box(s,x+2,y+2,7,7,ink);
        for(int i=0;i<11;i++) dot(s,x+i,y+9-i/2,0xffffff);
    }else if(id==1){
        for(int i=0;i<6;i++) box(s,x+5-i,y+i+2,1+i*2,1,ink);
        box(s,x+4,y+2,3,2,0xffffff);
    }else if(id==2){
        for(int i=0;i<4;i++) box(s,x+i%2*6,y+i/2*6,4,4,wm_tint[i]);
    }else{
        for(int i=0;i<4;i++){
            int h=2+(i*5)%9;
            box(s,x+3*i,y+10-h,2,h,ink);
        }
    }
}
static void bars(FrameSurface s,const Workspace *w){
    int active=wm_active(w);
    box(s,0,0,W,WM_TOP,0x090f21);
    box(s,3,2,95,16,0x354461);
    title(s,"F11 TOOLS",23,6,1,6,0xffdda3);
    box(s,101,2,75,16,0x223555);
    title(s,"F9 SETTINGS",106,6,1,6,0x82eed3);
    box(s,179,2,65,16,0x223555);
    title(s,"F8 FILES",188,6,1,6,0x82eed3);
    box(s,246,2,62,16,0x223555);
    title(s,"F10 APPS",253,5,1,6,0xffcf99);
    for(int i=0;i<WM_CAP;i++)
        box(s,254+12*i,14,9,2,i<w->count?0x82eed3:0x344263);
    box(s,310,2,86,16,0x222e4c);
    title(s,w->restore?"F7 RESTORE":"F7 DESKTOP",323,6,1,6,0xc2cbe6);
    box(s,0,WM_BOTTOM,W,H-WM_BOTTOM,0x090f21);
    box(s,4,276,32,20,w->menu?0xffdda3:0x82eed3);
    title(s,"F1",14,283,1,7,0x10152d);
    for(int i=0;i<WM_CAP;i++){
        const Pane *p=w->panes+i;
        int x=40+90*i;
        box(s,x,276,87,20,i==active?0x344263:0x161f39);
        shell_icon(s,x+9,281,i,wm_tint[i]);
        title(s,wm_names[i],x+27,283,1,7,p->opened?0xf5ebdf:0x9ca9c8);
        if(p->opened) box(s,x+5,294,i==active?77:p->hidden?8:28,2,wm_tint[i]);
    }
}
static void launcher(U32 *pixels,const Workspace *w){
    FrameSurface s={pixels,MENU_W,MENU_H,MENU_W};
    box(s,0,0,MENU_W,MENU_H,0x536181);
    box(s,1,1,MENU_W-2,MENU_H-2,0x10182f);
    title(s,"APPS",12,11,2,13,0xffdda3);
    title(s,"ESC CLOSE",110,15,1,6,0xbcc9e8);
    for(unsigned i=0;i<WM_CAP;i++){
        const Pane *p=w->panes+i;
        int y=ROW_Y+i*ROW_H;
        bool selected=i==w->selection;
        box(s,6,y,MENU_W-12,ROW_H-2,selected?0x324265:0x192442);
        if(selected) box(s,6,y,3,ROW_H-2,wm_tint[i]);
        shell_icon(s,17,y+9,i,wm_tint[i]);
        title(s,wm_names[i],39,y+11,1,7,0xffffff);
        title(s,!p->opened?"START":p->hidden?"RESUME":wm_active(w)==(int)i?"ACTIVE":"SWITCH",
              118,y+11,1,6,wm_tint[i]);
    }
    title(s,"F3 MIN   F4 MAX   F5 CLOSE",11,173,1,6,0xc2cbe6);
    for(int i=0;i<MENU_W*MENU_H;i++) pixels[i]|=0xff000000u;
}
