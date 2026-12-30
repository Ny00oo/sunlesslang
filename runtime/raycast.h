// Private CPU renderer included by the GDI host. Positions use 1000 units
// per cell, angles use tenths of a degree, positive toward increasing Y.
#ifndef SUNLESS_RAYCAST_H
#define SUNLESS_RAYCAST_H
#include <math.h>

enum { RW=300,RH=166,GRID=32,FOCAL=200 };
static struct {
    unsigned char cells[GRID][GRID],markers[GRID][GRID];
    int width,height,door[10];
    double x,y,c,s;
    uint32_t color[RH][RW];
    double depth[RH][RW];
    double focal;
    bool ready,optic;
} ray;

typedef struct { double d,u; int material,side; } RayHit;

static int material(int x,int y){
    if(x<0||y<0||x>=ray.width||y>=ray.height) return 2;
    return ray.cells[y][x];
}

static bool free_at(int x,int y){
    if(x<180||y<180||x>=ray.width*1000-180||y>=ray.height*1000-180) return false;
    for(int j=(y-180)/1000;j<=(y+180)/1000;j++)
        for(int i=(x-180)/1000;i<=(x+180)/1000;i++){
            int m=material(i,j);
            if(m&&(m<4||ray.door[m]!=1000)) return false;
        }
    return true;
}

// The same parameterized ray is used for wall depth, sight and hitscan.
// Doors slide toward +Y on a plane halfway across the cell.
static RayHit trace(double x,double y,double dx,double dy){
    int i=(int)x,j=(int)y,sx=dx<0?-1:1,sy=dy<0?-1:1;
    double ax=fabs(dx)<1e-10?1e20:1/fabs(dx);
    double ay=fabs(dy)<1e-10?1e20:1/fabs(dy);
    double tx=(sx>0?i+1-x:x-i)*ax,ty=(sy>0?j+1-y:y-j)*ay;
    for(int k=0;k<2*GRID+2;k++){
        int side=ty<tx;
        double d=side?ty:tx;
        if(side){j+=sy;ty+=ay;}else{i+=sx;tx+=ax;}
        int m=material(i,j);
        if(!m) continue;
        double u=side?x+d*dx:y+d*dy;
        if(m>=4){
            if(ray.door[m]==1000||fabs(dx)<1e-10) continue;
            double plane=(i+0.5-x)/dx;
            if(plane<d||plane>tx||plane>ty) continue;
            u=y+plane*dy-j-ray.door[m]/1000.0;
            if(u<0) continue;
            d=plane;side=0;
        }
        return (RayHit){d,u-floor(u),m,side};
    }
    return (RayHit){100,0,2,0};
}

static uint32_t shade(uint32_t c,int light){
    return ((((c&0xff00ff)*light)>>8)&0xff00ff)|((((c&0xff00)*light)>>8)&0xff00);
}

static uint32_t wall_texel(int m,int x,int y){
    if(y<3||y>=60) return y==2||y==60?0x536273:0x18202d;
    if(m==1){
        int u=(x+((y/12)%2)*16)%32;
        if(u<2||y%12<2) return 0x392937;
        if(u==2||y%12==2) return 0xe58c69;
        return shade(0xbd5948,215+(x*19+y*13+u*7)%41);
    }
    if(x<3||x>60) return 0x172531;
    if(m==2){
        if(y==9||y==54) return 0x76fff0;
        if(y%16==0||x==31) return 0x25394c;
        if((x%32==6||x%32==26)&&y%16==5) return 0xbfced4;
        return y%16==1?0x839bab:0x52667c;
    }
    if(y<12||y>52) return ((x+y)/6)%2?0xf9aa34:0x282736;
    if(x<7||x>56) return m==3?0x68ffbe:0xff773f;
    if(y>=23&&y<=40&&x>=16&&x<=47){
        if(m==3) return abs(y-32)==abs(x-32)/2||x==32?0x182435:0x63f9a4;
        return (abs(y-32)<3&&abs(x-32)<11)?0xffc258:0x24203b;
    }
    return x%9==0?0x3c4656:0x64768a;
}

static double radians(int angle){return (angle%3600)*0.0017453292519943296;}

static int ray_view(int x,int y,int angle,int zoom,int optic){
    ray.ready=false;
    if(zoom<100||zoom>140||optic<0||optic>1) return -1;
    ray.focal=FOCAL*zoom/100.0;
    ray.optic=optic!=0;
    if(!ray_target_ready()||!free_at(x,y)) return -1;
    ray.x=x/1000.0;ray.y=y/1000.0;
    ray.c=cos(radians(angle));ray.s=sin(radians(angle));
    memset(ray.markers,0,sizeof ray.markers);
    for(int i=0;i<RW;i++){
        if((i&15)==0&&watch_poll()) return -1;
        double t=(i+0.5-RW/2)/ray.focal;
        double dx=ray.c-t*ray.s,dy=ray.s+t*ray.c;
        RayHit hit=trace(ray.x,ray.y,dx,dy);
        int light=(int)((hit.side?198:256)/(1+hit.d*0.105));
        for(int j=0;j<RH;j++){
            double v=0.5+(j+0.5-RH/2)*hit.d/ray.focal;
            ray.depth[j][i]=hit.d;
            if(v>=0&&v<1){
                uint32_t c=wall_texel(hit.material,(int)(hit.u*64),(int)(v*64));
                ray.color[j][i]=shade(c,light);
            }else{
                double d=(ray.focal*0.5)/fabs(j+0.5-RH/2);
                int u=(int)floor((ray.x+d*dx)*64)&63;
                int w=(int)floor((ray.y+d*dy)*64)&63;
                uint32_t c;
                if(j<RH/2){
                    c=(u<3||w<3)?0x172634:0x394659;
                    if(u>14&&u<50&&w>26&&w<38) c=0xc6fffa;
                }else{
                    c=(u<2||w<2)?0x202433:((u/32+w/32)%2?0x586071:0x535b6b);
                    if(u==2||w==2) c=0x767a81;
                }
                ray.color[j][i]=shade(c,(int)(256/(1+d*0.17)));
            }
        }
    }
    ray.ready=true;
    return 1;
}

// 16 by 16 indexed pixel art. Transparent cells do not write depth.
static int paint_art(int x,int y,int size,int flash,const char *art,bool screen){
    static const uint32_t palette[]={0,0x101524,0x263346,0x455b70,0x8499a8,0xdae4dc,
        0xffffff,0x992d41,0xf14e39,0xff9635,0xffdc55,0x11666e,0x18b9bc,0x62fff1,0x9971ee,0x62e887};
    if(!ray.ready||!art||strlen(art)!=256||size<1||size>4000) return -1;
    double depth=0;
    int width,left,top;
    if(screen){
        if(x< -RW||x>RW||y< -RH||y>RH||size>16) return -1;
        width=size*16;left=x;top=y;
    }else{
        if(x<0||x>=ray.width*1000||y<0||y>=ray.height*1000) return -1;
        if(flash>=0) ray.markers[y/1000][x/1000]=1;
        double dx=x/1000.0-ray.x,dy=y/1000.0-ray.y;
        depth=dx*ray.c+dy*ray.s;
        if(depth<0.08) return 0;
        width=(int)(ray.focal*size/1000.0/depth);
        if(!width) return 0;
        left=(int)(RW/2+ray.focal*(dy*ray.c-dx*ray.s)/depth)-width/2;
        top=(int)(RH/2+ray.focal*0.5/depth)-width;
    }
    int visible=0,light=(int)(256/(1+depth*0.075));
    for(int j=top<0?0:top;j<RH&&j<top+width;j++){
        if((j&15)==0&&watch_poll()) return -1;
        for(int i=left<0?0:left;i<RW&&i<left+width;i++){
            if(!screen&&depth>=ray.depth[j][i]) continue;
            char p=art[((j-top)*16/width)*16+(i-left)*16/width];
            const char *digits="0123456789abcdef";
            const char *at=strchr(digits,p);
            if(!at||at==digits) continue;
            ray.color[j][i]=flash>0?0xffffff:shade(palette[at-digits],light);
            if(!screen) ray.depth[j][i]=depth;
            visible++;
        }
    }
    return visible;
}

// Tint four broken arcs at 50% opacity. Leave the crosshair and target clear.
static void scope_ring(void){
    for(int y=-18;y<=18;y++) for(int x=-18;x<=18;x++){
        int r2=x*x+y*y;
        if(r2<17*17||r2>=18*18||abs(x)<4||abs(y)<4) continue;
        uint32_t *p=&ray.color[RH/2+y][RW/2+x];
        *p=((*p&0xfefefe)>>1)+0x317f78;
    }
}

static int ray_present(int map){
    if(!ray.ready||!ray_target_ready()) return -1;
    if(ray.optic) scope_ring();
    if(map){
        for(int j=0;j<ray.height*4;j++) for(int i=0;i<ray.width*4;i++){
            int m=material(i/4,j/4);
            ray.color[j+4][i+4]=ray.markers[j/4][i/4]?0xff5642:
                m>=4?(ray.door[m]==1000?0x358569:0xffad39):m==3?0x63ffaa:m?0x667587:0x10182a;
        }
        for(int k=0;k<=6;k++){
            int i=4+(int)(ray.x*4+ray.c*k),j=4+(int)(ray.y*4+ray.s*k);
            if(i>=0&&j>=0&&i<RW&&j<RH) ray.color[j][i]=k<2?0xffffff:0x4effee;
        }
    }
#ifdef SUNLESS_X11
    for(int y=0;y<RH*2;y++) for(int x=0;x<RW*2;x++) pixels[y][x]=ray.color[y/2][x/2];
    int n=1;
#else
    BITMAPINFO info={0};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=RW;
    info.bmiHeader.biHeight=-RH;
    info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;
    if(!gl_cpu()) return -1;
    int n=StretchDIBits(gfx_mem,0,0,RW*2,RH*2,0,0,RW,RH,ray.color,&info,DIB_RGB_COLORS,SRCCOPY);
#endif
    ray.ready=false;
    return n>0?1:-1;
}

int win_ray(const char *op,const int *a,const char *art){
    if(!strcmp(op,"Row")){
        int j=a[0];
        if(!art||j<0||j>=GRID||strlen(art)<3||strlen(art)>GRID) return -1;
        int n=(int)strlen(art);
        if((j&&(j!=ray.height||n!=ray.width))||strspn(art,"0123456789")!=(size_t)n) return -1;
        if(!j){memset(ray.door,0,sizeof ray.door);ray.width=n;}
        for(int i=0;i<n;i++) ray.cells[j][i]=(unsigned char)(art[i]-'0');
        ray.height=j+1;ray.ready=false;
        return 1;
    }
    if(!strcmp(op,"Door")){
        if(a[0]<4||a[0]>9||a[1]<0||a[1]>1000) return -1;
        ray.door[a[0]]=a[1];
        return 1;
    }
    if(!strcmp(op,"Free")) return free_at(a[0],a[1]);
    if(!strcmp(op,"Cos")) return (int)lround(cos(radians(a[0]))*1000);
    if(!strcmp(op,"View")) return ray_view(a[0],a[1],a[2],100,0);
    if(!strcmp(op,"Scope")) return ray_view(a[0],a[1],a[2],a[3],a[4]);
    if(!strcmp(op,"Present")) return ray_present(a[0]);
    if(!strcmp(op,"Billboard")) return paint_art(a[0],a[1],a[2],a[3],art,false);
    if(!strcmp(op,"Stamp")) return paint_art(a[0],a[1],a[2],0,art,true);
    bool aim=!strcmp(op,"Aim");
    if(!aim&&strcmp(op,"Clear")) return -1;
    int x=a[0],y=a[1],u=a[aim?3:2],v=a[aim?4:3];
    if(!free_at(x,y)||u<0||v<0||u>=ray.width*1000||v>=ray.height*1000) return 0;
    double dx=(u-x)/1000.0,dy=(v-y)/1000.0;
    if(trace(x/1000.0,y/1000.0,dx,dy).d<1.0) return 0;
    if(!aim) return 1;
    double c=cos(radians(a[2])),s=sin(radians(a[2]));
    double depth=dx*c+dy*s;
    if(depth<=0||fabs(dx*s-dy*c)>0.245) return 0;
    return 1+(int)(depth*1000);
}
#endif
