#pragma once
#include "colors.h"
static const U32 wm_tint[]={0x82eed3,0xffbd89,0xc3a3ff,0x89c7ff};


static inline void app_pixels(U32 *pixels,int stride,int width,int height,unsigned id,U32 change){
    U32 tint=wm_tint[(id+change)%4];
    int scale=(width<height?width:height)/10;
    for(int j=0;j<height;j++) for(int i=0;i<width;i++){
        int dx=i-width/2,dy=j-height/2;
        U32 color=0x10152d;
        if(id==0){
            int d=dx*dx+dy*dy;
            if(noise(j*411+i)%107==1) color=0x7882a6;
            for(int k=3;k<=5;k+=2){
                int radius=k*scale;
                if(d>=radius*radius && d<radius*radius+radius*2) color=0x334a6a;
            }
            if(d<=4*scale*scale) color=blend(tint,0x214578,dy+2*scale,4*scale);
            int a=dx-3*scale,b=dy+4*scale;
            if(a*a+b*b<=scale*scale/5) color=0xffc28c;
            if(dx+3*scale>=0 && dx+3*scale<5 && dy>=0 && dy<5) color=tint;
            if(dx>-4*scale && dx<4*scale && (dy*4+dx+1600)%1600<8) color=0xffe6be;
        }else if(id==1){
            color=blend(0x483568,tint,j,height);
            int a=dx-width/5,b=dy+height/6;
            if(a*a+b*b<3*scale*scale) color=0xffefca;
            for(int layer=0;layer<3;layer++){
                int m=(i+layer*35+(change%7)*7)%90-45;
                if(m<0) m=-m;
                if(j>height*(36+layer*18)/100+m*height/136+(int)(noise(i/3+layer)%4))
                    color=layer==0?0x804d70:layer==1?0x43335d:0x1c2041;
            }
        }else if(id==2){
            int col=i*4/width,row=j*3/height;
            if(i*4%width>9 && j*3%height>9)
                color=blend(wm_tint[(col+change)%4],0x10152d,row,4);
        }else{
            int h=noise(i/6+change)%((unsigned)height/2);
            if(i%6<4 && dy>=-h && dy<=h) color=blend(tint,0x566db0,j,height);
        }
        pixels[j*stride+i]=color;
    }
}
