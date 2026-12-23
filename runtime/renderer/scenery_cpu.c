// PlatLand CPU rasterizer. Camera depth range 0.1..100, 256x256 RGB565 maps.
#include "scenery_internal.h"
#include <string.h>
#include <math.h>
static uint16_t (*pixels)[320];
static int (*depth)[320];
static const float *proj;
static int wrap;
typedef struct { float x,y,z,u,v; } Point;
typedef struct { float x,y,q,u,v; } Projected;
static void order(Projected *a,Projected *b){
    if(a->y>b->y){Projected t=*a;*a=*b;*b=t;}
}
static int texel(int v){return v<0?0:v>=65536?255:v>>8;}
static inline float mix(float a,float b,float f){return a+(b-a)*f;}
static Point cut(Point a,Point b,float plane){
    float f=(plane-a.z)/(b.z-a.z);
    Point c={mix(a.x,b.x,f),mix(a.y,b.y,f),plane,mix(a.u,b.u,f),mix(a.v,b.v,f)};
    return c;
}
static Projected project(Point p){
    float q=1/p.z;
    Projected v={160+160*proj[0]*p.x*q,120+120*proj[5]*p.y*q,q,p.u*q,p.v*q};
    return v;
}
static inline int lower(float v,int maxval){
    return v<0?0:v>=maxval?maxval:(int)(v+0.5f);
}
// Q16 UV from u/z and 1/z. Avoid ARM software division in the span loop.
static int reciprocal[4096];
static void initTable(){
    for(int i=0;i<4096;i++)reciprocal[i]=0x80000000u/(4096+i);
}
static inline void coords(int u,int v,int q,int *s,int *t){
    int n=31-__builtin_clz((unsigned)q);
    int idx=n>=12?q>>(n-12):q<<(12-n);
    int r=reciprocal[idx-4096];
    *s=((int64_t)u*r)>>(n+3);
    *t=((int64_t)v*r)>>(n+3);
}
static inline int clip(int x){return x<0?0:x>320?320:x;}
// Bound conversions at nearly edge-on triangles even for subpixel edges.
static inline int fixed(float f){return f>2147483520.f?2147483520:f< -2147483520.f?-2147483520:(int)f;}
static void scan(Projected a,Projected b,Projected c,const uint16_t *map){
    float x1=b.x-a.x,y1=b.y-a.y,x2=c.x-a.x,y2=c.y-a.y;
    float area=x1*y2-x2*y1;
    if(area<0.0001f)return;
    float k=67108864.0f/area;
#define GRAD(v) float v##x=((b.v-a.v)*y2-(c.v-a.v)*y1)*k,v##y=((c.v-a.v)*x1-(b.v-a.v)*x2)*k
    GRAD(q);GRAD(u);GRAD(v);
#undef GRAD
    order(&a,&b);
    order(&b,&c);
    order(&a,&b);
    int top=lower(a.y,240),bottom=lower(c.y,240);
    if(top>=bottom)return;
    float dx=(c.x-a.x)/(c.y-a.y);
    for(int part=0;part<2;part++){
        Projected l=part?b:a,h=part?c:b;
        int y0=lower(l.y,240),y1=lower(h.y,240);
        if(y0>=y1)continue;
        float ds=(h.x-l.x)/(h.y-l.y);
        int left=fixed((a.x+dx*(y0+.5f-a.y))*65536)+32768;
        int right=fixed((l.x+ds*(y0+.5f-l.y))*65536)+32768;
        int dl=fixed(dx*65536),dr=fixed(ds*65536);
        // Anchor at the nearest visible column, keeping gradients local.
        int origin=lower(a.x,320);
#define ROW(f) int f##row=fixed(a.f*67108864.f+f##y*(y0+.5f-a.y)+f##x*(origin+.5f-a.x))
        ROW(q);ROW(u);ROW(v);
#undef ROW
        int dq=fixed(qx),du=fixed(ux),dv=fixed(vx);
        int eq=fixed(qy),eu=fixed(uy),ev=fixed(vy);
        for(int y=y0;y<y1;y++,left+=dl,right+=dr,qrow+=eq,urow+=eu,vrow+=ev){
            int x=clip(left>>16),end=clip(right>>16);
            if(x>end){int swap=x;x=end;end=swap;}
            if(x==end)continue;
            int d=x-origin;
            int q=qrow+d*dq,u=urow+d*du,v=vrow+d*dv;
            if(q<=0)continue;
            int s,t;coords(u,v,q,&s,&t);
            while(x<end){
                int n=end-x<8?end-x:8;
                int next=q+dq*n;
                if(next<=0)break;
                u+=du*n;v+=dv*n;
                int sn,tn;coords(u,v,next,&sn,&tn);
                int sx=n==8?(sn-s)>>3:(sn-s)/n,tx=n==8?(tn-t)>>3:(tn-t)/n;
                for(int j=0;j<n;j++,x++,q+=dq,s+=sx,t+=tx){
                    if(q>=depth[y][x]){
                        depth[y][x]=q;
                        pixels[239-y][x]=map[wrap?((t&0xff00)|((s>>8)&255)):texel(t)*256+texel(s)];
                    }
                }
                s=sn;t=tn;
            }
        }
    }
}

static int clipDepth(const Point *in,int n,Point *out,float plane,int far){
    int used=0;
    for(int i=0;i<n;i++){
        Point a=in[i?i-1:n-1],b=in[i];
        int aa=far?a.z<=plane:a.z>=plane,bb=far?b.z<=plane:b.z>=plane;
        if(aa!=bb)out[used++]=cut(a,b,plane);
        if(bb)out[used++]=b;
    }
    return used;
}
void static_cpu(IsoCanvas *canvas,Scenery *s,const StaticCamera *cam){
    if(!reciprocal[0])initTable();
    pixels=canvas->rgb;depth=s->scratch;proj=cam->projection;
    memset(depth,0,320*240*4);
    Point *eye=(Point *)(depth+240);
    Projected *screen=(Projected *)(eye+4096);
    for(unsigned j=0;j<s->count;j++){
        Surface *m=&s->surfaces[j];
        if(!m->visible)continue;
        const float *mat=cam->view,*p=m->coords,*uv=p+m->nv*3;
        const uint16_t *idx=m->indices,*map=s->images[m->map].rgb;
        wrap=s->images[m->map].repeat;
        for(unsigned i=0;i<m->nv;i++,p+=3,uv+=2){
            Point *a=eye+i;
            a->x=mat[0]*p[0]+mat[4]*p[1]+mat[8]*p[2]+mat[12];
            a->y=mat[1]*p[0]+mat[5]*p[1]+mat[9]*p[2]+mat[13];
            a->z=-(mat[2]*p[0]+mat[6]*p[1]+mat[10]*p[2]+mat[14]);
            a->u=uv[0];a->v=uv[1];
            if(a->z>=.1f&&a->z<=100)screen[i]=project(*a);
        }
        for(unsigned i=0;i<m->ni;i+=3){
            const uint16_t *id=idx+i;
            int near=0,far=0;
            for(int h=0;h<3;h++){near+=eye[id[h]].z<.1f;far+=eye[id[h]].z>100;}
            if(near==3||far==3)continue;
            if(!near&&!far){scan(screen[id[0]],screen[id[1]],screen[id[2]],map);continue;}
            Point a[6]={eye[id[0]],eye[id[1]],eye[id[2]]},b[6];
            int n=clipDepth(a,3,b,.1f,0);
            n=clipDepth(b,n,a,100,1);
            for(int h=2;h<n;h++)scan(project(a[0]),project(a[h-1]),project(a[h]),map);
        }
    }
}
