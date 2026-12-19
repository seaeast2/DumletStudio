// RGB565 software path shared by SDL 1.2 and the offline frame test.
#include "render.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

typedef struct { unsigned color; int motion, n, v[128]; } Shape;
typedef struct { int x,y,z; } Point;
static Shape shapes[512];
static int count, mode;
Offset offsets[GROUPS];
uint16_t pixels[HEIGHT][WIDTH];
static int depth[HEIGHT][WIDTH];

int load_level(const char *path) {
    FILE *f=fopen(path,"r");
    int tag;
    if(!f) return 0;
    count=0;
    mode=0;
    while((tag=fgetc(f))!=EOF) {
        if(tag=='\n'||tag=='\r') continue;
        if(count>=512 || (tag!='P' && tag!='B') || (mode && tag!=mode)) goto error;
        mode=tag;
        Shape *s=&shapes[count++];
        if(fscanf(f,"%x",&s->color)!=1) goto error;
        int size=24;
        if(tag=='P') {
            if(fscanf(f,"%d%d",&s->motion,&s->n)!=2 || s->n<3 || s->n>64 || s->motion<0 || s->motion>=GROUPS) goto error;
            size=s->n*2;
        }
        for(int i=0;i<size;i++)
            if(fscanf(f,"%d",&s->v[i])!=1 || s->v[i]<-16000 || s->v[i]>16000) goto error;
    }
    fclose(f);
    return count;
error:
    fclose(f);
    return 0;
}
static uint16_t rgb(unsigned col,int k) {
    int r=(col>>16&255)*k/256, g=(col>>8&255)*k/256, b=(col&255)*k/256;
    return (r>>3)<<11 | (g>>2)<<5 | b>>3;
}
static void polygon(Shape *s,int dx,int dy) {
    uint16_t ink=rgb(s->color,256);
    int low=HEIGHT,high=0;
    for(int i=0;i<s->n;i++){
        int y=s->v[2*i+1]+dy;
        if(y<low) low=y;
        if(y>high) high=y;
    }
    for(int y=low<0?0:low;y<high && y<HEIGHT;y++){
        int cuts[64],n=0;
        for(int i=0,j=s->n-1;i<s->n;j=i++){
            int x0=s->v[2*j]+dx, y0=s->v[2*j+1]+dy;
            int x1=s->v[2*i]+dx, y1=s->v[2*i+1]+dy;
            if((y0>y)==(y1>y)) continue;
            int x=x0+(x1-x0)*(y-y0)/(y1-y0), k=n++;
            while(k && cuts[k-1]>x){cuts[k]=cuts[k-1];k--;}
            cuts[k]=x;
        }
        for(int i=0;i+1<n;i+=2)
            for(int x=cuts[i]<0?0:cuts[i];x<cuts[i+1] && x<WIDTH;x++) pixels[y][x]=ink;
    }
}
static int edge(Point a,Point b,int x,int y){
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}
// Interpolate reciprocal depth across each scanline. No per-pixel division.
static void triangle(Point a,Point b,Point c,uint16_t ink){
    int area=edge(a,b,c.x,c.y);
    if(area<=0) return;
    int minx=a.x,maxx=a.x,miny=a.y,maxy=a.y;
    Point q[2]={b,c};
    for(int i=0;i<2;i++){
        if(q[i].x<minx) minx=q[i].x;
        if(q[i].x>maxx) maxx=q[i].x;
        if(q[i].y<miny) miny=q[i].y;
        if(q[i].y>maxy) maxy=q[i].y;
    }
    if(minx<0) minx=0;
    if(miny<0) miny=0;
    int du=b.y-c.y,dv=c.y-a.y;
    int dz=((int64_t)du*(a.z-c.z)+(int64_t)dv*(b.z-c.z))/area;
    for(int y=miny;y<=maxy && y<HEIGHT;y++){
        int u=edge(b,c,minx,y),v=edge(c,a,minx,y);
        int64_t z=c.z+((int64_t)u*(a.z-c.z)+(int64_t)v*(b.z-c.z))/area;
        for(int x=minx;x<=maxx && x<WIDTH;x++,u+=du,v+=dv,z+=dz){
            if(u>=0 && v>=0 && u+v<=area && z>depth[y][x]){
                pixels[y][x]=ink;
                depth[y][x]=(int)z;
            }
        }
    }
}
static void flight(int yaw,int pitch,int roll){
    static const int faces[6][4]={{0,1,3,2},{4,6,7,5},{0,2,6,4},{1,5,7,3},{0,4,5,1},{2,3,7,6}};
    const float r=0.017453293f;
    float sy=sinf(yaw*r),cy=cosf(yaw*r),sx=sinf(pitch*r),cx=cosf(pitch*r);
    float sz=sinf(roll*r),cz=cosf(roll*r);
    memset(depth,0,sizeof(depth));
    for(int y=0;y<HEIGHT;y++){
        unsigned color=(29+y/2)*65536u+(115+y/3)*256u+174+y/4;
        for(int x=0;x<WIDTH;x++) pixels[y][x]=rgb(color,256);
    }
    for(int i=0;i<count;i++){
        Point pts[8];
        float v[8][3];
        int clipped=0;
        for(int j=0;j<8;j++){
            int *p=&shapes[i].v[3*j];
            float x=cy*p[0]+sy*p[2],z=cy*p[2]-sy*p[0];
            float y=cx*p[1]-sx*z;
            v[j][0]=cz*x-sz*y; v[j][1]=sz*x+cz*y; v[j][2]=sx*p[1]+cx*z;
            float distance=9400-v[j][2];
            if(distance<1000){clipped=1;break;}
            pts[j]=(Point){160+300*v[j][0]/distance,120-300*v[j][1]/distance,100000000000.0f/distance};
        }
        if(clipped) continue;
        for(int f=0;f<6;f++){
            const int *id=faces[f];
            Point a=pts[id[0]],b=pts[id[1]],c=pts[id[2]],d=pts[id[3]];
            if(edge(a,b,c.x,c.y)<=0) continue;
            float u[3],w[3];
            for(int j=0;j<3;j++){
                u[j]=v[id[1]][j]-v[id[0]][j];
                w[j]=v[id[3]][j]-v[id[0]][j];
            }
            float nx=w[1]*u[2]-w[2]*u[1],ny=w[2]*u[0]-w[0]*u[2],nz=w[0]*u[1]-w[1]*u[0];
            float dot=(-.36f*nx+.8f*ny+.46f*nz)/sqrtf(nx*nx+ny*ny+nz*nz+1);
            uint16_t ink=rgb(shapes[i].color,130+(int)(126*(dot>0?dot:0)));
            triangle(a,b,c,ink);
            triangle(a,c,d,ink);
        }
    }
}
void draw_frame(int a,int b,int c){
    if(mode=='B'){flight(a,b,c);return;}
    memset(pixels,0,sizeof(pixels));
    for(int i=0;i<count;i++){
        Shape *s=&shapes[i];
        int drift=c%128;
        if(drift>64) drift=128-drift;
        if(s->motion>=3){
            Offset offset=offsets[s->motion];
            polygon(s,offset.x,offset.y);
            continue;
        }
        polygon(s,s->motion==1?a:s->motion==2?drift/4-8:0,s->motion==1?b:0);
    }
}
