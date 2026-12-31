#pragma once
#include "framebuffer.h"

enum { W=400, H=300 };
static void dot(FrameSurface s,int x,int y,U32 color){
    if((unsigned)x<(unsigned)s.width && (unsigned)y<(unsigned)s.height)
        s.pixels[y*s.stride+x]=color;
}
static void box(FrameSurface s,int x,int y,int w,int h,U32 color){
    for(int j=0;j<h;j++) for(int i=0;i<w;i++) dot(s,x+i,y+j,color);
}

static U32 noise(U32 i){
    i^=i>>16; i*=0x7feb352du; i^=i>>15; i*=0x846ca68bu;
    return i^(i>>16);
}
static U32 blend(U32 a,U32 b,int n,int scale){
    U32 c=0;
    for(int shift=0;shift<=16;shift+=8){
        int l=(a>>shift)&255,r=(b>>shift)&255;
        c|=(U32)((l*(scale-n)+r*n)/scale)<<shift;
    }
    return c;
}

/* Five columns, low bit at the top. */
static void title(FrameSurface s,const char *text,int x,int y,int scale,int step,U32 c){
    static const Byte letters[36][5]={
        {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
        {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
        {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
        {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
        {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
        {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
        {3,4,120,4,3},{97,81,73,69,67},
        {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
        {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,50},{1,113,9,5,3},
        {54,73,73,73,54},{38,73,73,73,62}
    };
    for(;*text;text++,x+=step){
        int k=*text;
        if(k=='.'){ dot(s,x+2,y+6,c); continue; }
        if(k==' ') continue;
        int idx=k>='A'?k-'A':26+k-'0';
        if((unsigned)idx>=36) continue;
        for(int i=0;i<5;i++) for(int j=0;j<7;j++)
            if(letters[idx][i]&(1<<j)) box(s,x+scale*i,y+scale*j,scale,scale,c);
    }
}

static void pine(FrameSurface s,int x,int y,int h,U32 c){
    box(s,x,y-h,1,h,c);
    int tiers=h/8+3;
    for(int j=1;j<=tiers;j++){
        int tip=y-h+(j-1)*h*3/(4*tiers), r=1+(j*h)/(6*tiers);
        for(int k=0;k<=r;k++){
            int b=k*3/4+((noise(x*101+j*91+k)&3)==0);
            box(s,x-k,tip+b,1,1+(r-k)*2/3,c);
            box(s,x+k,tip+b,1,1+(r-k)*2/3,c);
        }
    }
}

/* Integer-only reference scene. The far ridges, lake and canopy use
   separate deterministic seeds. No assets or fonts come from firmware. */
static void landscape(FrameSurface s,Display d){
    for(int y=0;y<190;y++) for(int x=0;x<W;x++){
        int dx=x-200,dy=y-113,r=dx*dx+dy*dy;
        U32 c=y<120?blend(0x080e27,0x523477,y,120):
                       blend(0x523477,0xff8167,y-120,70);
        if(r<10000) c=blend(c,0xff9d64,10000-r,14200);
        if(r<2500) c=blend(c,0xffdc87,2500-r,2700);
        if(r<=33*33) c=0xffefad;
        if(r<=30*30) c=blend(0x13132e,0x3c214b,y-83,60);
        dot(s,x,y,c);
    }
    for(U32 i=0;i<270;i++){
        int x=noise(i+42)%W,y=noise(i+892)%145;
        if((x-200)*(x-200)+(y-113)*(y-113)<1700 || (y<64 && x>80 && x<320)) continue;
        if(i%18==0){
            box(s,x-2,y,5,1,0xaaa0db);
            box(s,x,y-2,1,5,0xaaa0db);
        }
        dot(s,x,y,i%3?0xb7a6da:0xfff3cd);
    }
#ifndef DESKTOP_WM
    title(s,"SUNLESS",95,29,4,32,0xffefd2);
#endif
    static const Byte ridge[3][21]={
        {128,146,131,150,137,119,135,150,142,156,162,149,152,134,144,122,138,130,148,133,126},
        {130,120,138,147,157,150,162,174,162,172,181,170,155,161,142,147,152,141,121,135,112},
        {141,151,154,168,174,178,183,181,185,188,190,185,179,174,172,164,159,164,143,135,139}
    };
    static const U32 tones[]={0x804271,0x462e63,0x241e48};
    for(int layer=0;layer<3;layer++) for(int x=0;x<W;x++){
        int t=x%20,i=x/20;
        int h=(ridge[layer][i]*(20-t)+ridge[layer][i+1]*t)/20;
        h+=(int)(noise(x/3+layer*401)%5)-2;
        box(s,x,h,1,190-h,tones[layer]);
        if(layer==2 && (x<140 || x>253) && x%3==0)
            pine(s,x,h+3,5+noise(x)%17,tones[layer]);
    }
    for(int y=190;y<274;y++) for(int x=0;x<W;x++){
        U32 key=noise(y*97+x/(2+y%9));
        U32 c=blend(0xae526b,0x101932,y-190,84);
        int delta=x-200;
        if(delta*delta<(int)(key%1200)+10*(y-190) && (key&7)>3)
            c=blend(0xffda82,0xdb6462,y-190,84);
        else if(key%5==1) c=blend(c,0x182043,1,4);
        dot(s,x,y,c);
    }
    for(int layer=0;layer<3;layer++) for(int x=0;x<W;x++){
        int m=x<200?x:399-x;
        int h=179+m/2+noise(x/8)%8;
        if(!layer) box(s,x,h,1,274-h,0x10142e);
        if(layer==1 && m<114 && x%6==0) pine(s,x,h+3,11+(114-m)/2+noise(x)%20,0x10142e);
        if(layer==2 && m<91){
            int base=211+m*2/3+noise(x/10)%7;
            box(s,x,base,1,274-base,0x080f21);
            if(x%11==0) pine(s,x,base+6,25+(91-m)/2+noise(72+x)%50,0x080f21);
        }
    }
    box(s,0,274,W,26,0x080f21);
    title(s,"M17.4",13,284,1,7,0xffdc89);
    title(s,"FRAMEBUFFER",60,284,1,7,0xd7d6e8);
    static const U32 palette[]={0xf15f63,0xffb063,0xffefae,0x70debf,0x6694ee,0xb682df};
    for(int i=0;i<6;i++) box(s,166+12*i,284,10,7,palette[i]);
    title(s,d.width==800?"800 X 600":"1024 X 768",277,284,1,7,0xd7d6e8);
    title(s,"OK",371,284,1,7,0x70debf);
}

static inline void cursor(FrameSurface s,int x,int y){
    static const char shape[][11]={
        "#","##","#.#","#..#","#...#","#....#","#.....#","#......#",
        "#.......#","#....#####","#..#.#","#.# #.#","##  #.#","     #"
    };
    for(int j=0;j<14;j++) for(int i=0;shape[j][i];i++){
        char c=shape[j][i];
        if(c!=' ') dot(s,x+i,y+j,c=='#'?0x06091b:0xffffff);
    }
}
