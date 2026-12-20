#ifndef STUDIO_LIGHT_H
#define STUDIO_LIGHT_H
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

// Eight-unit spacing, including both edges of a 256-unit patch.
// Positions are absolute. Adjacent map regions query the same sample.
enum { LT_SIDE=33, LT_STEP=8, LT_MAX=33, LT_WALLS=64 };
typedef struct { int x,z,right,back,bottom,top; } LtWall;
typedef struct { int x,y,z,r,red,green,blue,power,pulse,dynamic; } LtLamp;
typedef struct {
    int x,y,z,r;
    uint8_t sample[LT_SIDE][LT_SIDE],edge[LT_SIDE][LT_SIDE];
} LtPatch;
typedef struct {
    LtWall wall[LT_WALLS];
    int walls;
    LtLamp lamp[LT_MAX];
    LtPatch patch[LT_MAX];
    uint32_t rgb[LT_MAX][256];
    int list[LT_MAX],count,dynamic,baked;
    uint64_t previous;
} LtScene;

static inline int lt_blocked(const LtScene *s,int x,int z,int y,int a,int b){
    // Segment vs rectangle on its two axes and the segment normal.
    for(int i=0;i<s->walls;i++){
        const LtWall *w=s->wall+i;
        if(w->top<=0||w->bottom>y||(x<w->x&&a<w->x)||(x>w->right&&a>w->right)||
           (z<w->z&&b<w->z)||(z>w->back&&b>w->back))continue;
        int dx=a-x,dz=b-z;
        if(abs((w->x+w->right-2*x)*dz-(w->z+w->back-2*z)*dx)<=
           (w->right-w->x)*abs(dz)+(w->back-w->z)*abs(dx))return 1;
    }
    return 0;
}
static inline void lt_bake(LtScene *s,int id){
    LtLamp *l=s->lamp+id;
    LtPatch *p=s->patch+id;
    for(int i=0;i<256;i++){
        unsigned t=i*l->power>>8;
        s->rgb[id][i]=((t*l->red>>11)<<11)|((t*l->green>>10)<<21)|(t*l->blue>>11);
    }
    if(l->r==p->r&&l->x==p->x&&l->y==p->y&&l->z==p->z)return;
    p->x=l->x;p->y=l->y;p->z=l->z;p->r=l->r;s->baked++;
    int radius=l->r*l->r;
    for(int j=0;j<LT_SIDE;j++)for(int i=0;i<LT_SIDE;i++){
        int dx=(i-16)*8,dz=(j-16)*8;
        int d=radius-dx*dx-dz*dz-l->y*l->y;
        int blocked=lt_blocked(s,l->x,l->z,l->y,l->x+dx,l->z+dz);
        p->edge[j][i]=blocked;
        int t=d>0?d*255/radius:0;
        p->sample[j][i]=(t*t+127)/255;
    }
}
static inline int lt_weight(const LtScene *s,int id,int x,int z){
    const LtPatch *p=s->patch+id;
    int dx=x-p->x,dz=z-p->z;
    if(dx*dx+dz*dz+p->y*p->y>=p->r*p->r)return 0;
    int i=(dx+128)>>3,j=(dz+128)>>3,u=dx&7,v=dz&7;
    const uint8_t *a=p->sample[j]+i,*b=p->sample[j+1]+i;
    const uint8_t *e=p->edge[j]+i,*f=p->edge[j+1]+i;
    if(e[0]&e[1]&f[0]&f[1])return 0;
    if((e[0]|e[1]|f[0]|f[1])&&lt_blocked(s,p->x,p->z,p->y,x,z))return 0;
    return (((8-u)*a[0]+u*a[1])*(8-v)+((8-u)*b[0]+u*b[1])*v+32)>>6;
}
static inline int lt_sat(int v,int max){return v>max?max:v;}
static inline uint16_t lt_color(int c,int r,int g,int b){
    return (lt_sat(((c>>11)*r+64)>>7,31)<<11)|
           (lt_sat((((c>>5)&63)*g+64)>>7,63)<<5)|lt_sat(((c&31)*b+64)>>7,31);
}
static inline uint16_t lt_add(int c,const LtLamp *l,int amount){
    return (lt_sat((c>>11)+((amount*l->red)>>11),31)<<11)|
           (lt_sat(((c>>5)&63)+((amount*l->green)>>10),63)<<5)|
            lt_sat((c&31)+((amount*l->blue)>>11),31);
}

// Interpolate once per crossed grid cell. Only cells crossed by a shadow
// boundary need exact segment tests for individual floor pixels.
static inline void lt_span(const LtScene *s,int id,uint16_t *row,int u,int end,int x,int step,int z){
    const LtLamp *l=s->lamp+id;
    const LtPatch *p=s->patch+id;
    int dz=z-l->z,v=dz&7,j=(dz+128)>>3;
    int radius=l->r*l->r-dz*dz-l->y*l->y;
    if(radius<=0)return;
    x-=l->x*4096;
    while(u<end){
        int dx=x>>12;
        if(dx>=l->r)break;
        if(dx<=-l->r){x+=step;u++;continue;}
        int i=(dx+128)>>3;
        const uint8_t *a=p->sample[j]+i,*b=p->sample[j+1]+i;
        const uint8_t *e=p->edge[j]+i,*f=p->edge[j+1]+i;
        int edge=e[0]+e[1]+f[0]+f[1];
        int base=(8-v)*a[0]+v*b[0],diff=(8-v)*a[1]+v*b[1]-base;
        int next=(i-15)*32768;
        if(edge==4||(!base&&!diff)){
            do{u++;x+=step;}while(x<next&&u<end);
            continue;
        }
        do{
            dx=x>>12;
            if(dx*dx<radius&&(!edge||!lt_blocked(s,l->x,l->z,l->y,l->x+dx,z))){
                int value=(base*8+(dx&7)*diff+32)>>6;
                // Expand G above R, leaving a carry bit after each channel.
                unsigned c=row[u],sum=((c&0xf81f)|((c&0x7e0)<<16))+s->rgb[id][value];
                unsigned rb=sum&0x10020,g=sum&0x08000000;
                sum|=(rb-(rb>>5))|(g-(g>>6));
                row[u]=(sum&0xf81f)|((sum>>16)&0x7e0);
            }
            x+=step;u++;
        }while(x<next&&u<end);
    }
}
#endif
