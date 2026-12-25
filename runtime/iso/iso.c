#include "iso.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int is_pow2(unsigned v){return v && (v&(v-1))==0;}
void iso_free(IsoMesh *m){
    free(m->v); free(m->f); free(m->uv); free(m->tex); *m=(IsoMesh){0};
}
/* Little endian bank.
   Legacy chunk: u16 nv, u16 nf, v[nv], f[nf].
   DTM1 chunk:   "DTM1", u16 nv, nf, tex_w, tex_h, flags, reserved,
                 v[nv], f[nf], uv[nf*3], tex[tex_w*tex_h]. */
int iso_read(FILE *in,IsoMesh *m){
    *m=(IsoMesh){0};
    uint16_t count[2];
    if(fread(count,2,2,in)!=2) return 0;
    int has_uv=0;
    uint16_t tw=0,th=0,tflags=0;
    if(!memcmp(count,"DTM1",4)){
        uint16_t meta[6];
        if(fread(meta,2,6,in)!=6) return 0;
        count[0]=meta[0]; count[1]=meta[1];
        tw=meta[2]; th=meta[3]; tflags=meta[4];
        if(meta[5] || (tflags&~ISO_TEX_ALPHA)) return 0;
        if((tw||th) && (!is_pow2(tw)||!is_pow2(th)||tw>ISO_TEX_LIMIT||th>ISO_TEX_LIMIT)) return 0;
        has_uv=1;
    }
    if(!count[0] || count[0]>ISO_VERTEX_LIMIT || count[1]>ISO_FACE_LIMIT) return 0;
    m->nv=count[0]; m->nf=count[1];
    m->v=calloc(m->nv,sizeof *m->v);
    m->f=calloc(m->nf,sizeof *m->f);
    if(!m->v || !m->f || fread(m->v,sizeof *m->v,m->nv,in)!=m->nv ||
       fread(m->f,sizeof *m->f,m->nf,in)!=m->nf) goto fail;
    if(has_uv){
        m->uv=calloc((size_t)m->nf*3,sizeof *m->uv);
        if(!m->uv || fread(m->uv,sizeof *m->uv,(size_t)m->nf*3,in)!=(size_t)m->nf*3) goto fail;
        if(tw && th){
            size_t px=(size_t)tw*th;
            m->tex=malloc(px*sizeof *m->tex);
            if(!m->tex || fread(m->tex,sizeof *m->tex,px,in)!=px) goto fail;
            m->tex_w=tw; m->tex_h=th; m->tex_flags=tflags;
        }
    }
    for(unsigned i=0;i<m->nv;i++){
        IsoPoint p=m->v[i];
        if(abs(p.x)>512 || abs(p.y)>512 || abs(p.z)>512) goto fail;
    }
    for(unsigned i=0;i<m->nf;i++){
        IsoFace t=m->f[i];
        if(t.a>=m->nv || t.b>=m->nv || t.c>=m->nv) goto fail;
    }
    return 1;
fail:
    iso_free(m); return 0;
}
static const int sine[16]={0,49,91,118,128,118,91,49,0,-49,-91,-118,-128,-118,-91,-49};
/* Quarter-wave sine table (0..64 -> 0..128) for deterministic 256-step rotation. */
static const uint8_t qsin[65]={
    0,3,6,9,13,16,19,22,25,28,31,34,37,40,43,46,49,52,55,58,60,63,66,68,71,74,76,79,81,84,86,88,
    91,93,95,97,99,101,103,105,107,108,110,112,113,115,116,117,118,120,121,122,123,124,124,125,126,126,127,127,127,128,128,128,128
};
static int sin256(int a){
    a&=255;
    if(a<=64)return qsin[a];
    if(a<=128)return qsin[128-a];
    if(a<=192)return -qsin[a-128];
    return -qsin[256-a];
}
void iso_turn_sc(int turn,int *s,int *c){
    if(turn&ISO_TURN_FINE){
        *s=sin256(turn);
        *c=sin256(turn+64);
    }else{
        *s=sine[turn&15];
        *c=sine[(turn+4)&15];
    }
}
static IsoCamera activeCam;
void iso_camera_set(const IsoCamera *cam){
    if(!cam||!cam->active){activeCam=(IsoCamera){0};return;}
    activeCam=*cam;
    if(activeCam.fov_y<20)activeCam.fov_y=20;
    if(activeCam.fov_y>120)activeCam.fov_y=120;
    if(activeCam.near_z<4)activeCam.near_z=4;
    if(activeCam.far_z<=activeCam.near_z+16)activeCam.far_z=activeCam.near_z+1024;
}
const IsoCamera *iso_camera_get(void){return &activeCam;}
/* Increment edge functions along scanlines. No per-pixel division. */
static void tri(IsoCanvas *dst,IsoPoint a,IsoPoint b,IsoPoint c,uint16_t rgb){
    int x0=a.x,x1=a.x,y0=a.y,y1=a.y;
    if(b.x<x0)x0=b.x;
    if(c.x<x0)x0=c.x;
    if(b.x>x1)x1=b.x;
    if(c.x>x1)x1=c.x;
    if(b.y<y0)y0=b.y;
    if(c.y<y0)y0=c.y;
    if(b.y>y1)y1=b.y;
    if(c.y>y1)y1=c.y;
    if(x0<0)x0=0;
    if(y0<0)y0=0;
    if(x1>319)x1=319;
    if(y1>239)y1=239;
    int dx=b.x-a.x,dy=b.y-a.y,ex=c.x-a.x,ey=c.y-a.y;
    int area=dx*ey-dy*ex;
    if(!area)return;
    int sign=area<0?-1:1;
    dx*=sign;dy*=sign;ex*=sign;ey*=sign;area*=sign;
    int depth=a.z+b.z+c.z;
    for(int y=y0;y<=y1;y++){
        int u=(x0-a.x)*ey-(y-a.y)*ex,v=(y-a.y)*dx-(x0-a.x)*dy;
        for(int x=x0;x<=x1;x++,u+=ey,v-=dy){
            if(u>=0 && v>=0 && u+v<=area && depth>=dst->z[y][x]){
                dst->rgb[y][x]=rgb;dst->z[y][x]=depth;
            }
        }
    }
}
static void draw(int perspective,IsoCanvas *dst,const IsoMesh *m,int x,int y,int z,int size,int turn,int stride,int flash){
    static IsoPoint p[ISO_VERTEX_LIMIT];
    if(m->nv>ISO_VERTEX_LIMIT || m->nf>ISO_FACE_LIMIT)return;
    int s,c;
    iso_turn_sc(turn,&s,&c);
    for(unsigned i=0;i<m->nv;i++){
        IsoPoint v=m->v[i];
        if(v.y<48) v.z+=(v.x<0?-stride:stride)*(48-v.y)/48;
        int xx=x+(((v.x*c+v.z*s)*size+8192)>>14);
        int zz=z+(((v.z*c-v.x*s)*size+8192)>>14);
        int yy=y+((v.y*size+64)>>7);
        if(perspective)iso_project(xx,yy,zz,&p[i]);
        else p[i]=(IsoPoint){xx,((zz*5-yy*6+4)>>3),zz*6+yy*5};
    }
    for(unsigned i=0;i<m->nf;i++){
        IsoFace t=m->f[i];
        if(perspective && (p[t.a].z==-32768 || p[t.b].z==-32768 || p[t.c].z==-32768))continue;
        tri(dst,p[t.a],p[t.b],p[t.c],flash?0xffff:t.color);
    }
}

int iso_project(int x,int y,int z,IsoPoint *out){
    if(activeCam.active){
        float deg=(float)3.14159265f/180.0f;
        float yr=(float)activeCam.yaw*0.5f*deg;
        float pr=(float)activeCam.pitch*0.5f*deg;
        float cy=cosf(yr),sy=sinf(yr),cp=cosf(pr),sp=sinf(pr);
        float dx=(float)(x-activeCam.x);
        float dy=(float)(y-activeCam.y);
        float dz=(float)(z-activeCam.z);
        float vx=cy*dx-sy*dz;
        float vy=sp*sy*dx+cp*dy+sp*cy*dz;
        float vz=cp*sy*dx-sp*dy+cp*cy*dz;
        float depth=-vz;
        if(depth<(float)activeCam.near_z || depth>(float)activeCam.far_z){
            *out=(IsoPoint){-4096,-4096,-32768};return 0;
        }
        float scale=120.0f/tanf((float)activeCam.fov_y*0.5f*deg);
        int sx=160+(int)(vx*scale/depth);
        int sy_px=120-(int)(vy*scale/depth);
        int sz=(int)(((float)activeCam.far_z-depth)*1600.0f/(float)(activeCam.far_z-activeCam.near_z));
        if(sz<-16000)sz=-16000;
        if(sz>16000)sz=16000;
        *out=(IsoPoint){sx,sy_px,sz};
        return 1;
    }
    int d=1600-4*z-3*y;
    if(d<200 || d>3200){*out=(IsoPoint){-4096,-4096,-32768};return 0;}
    *out=(IsoPoint){160+1600*x/d,120+320*(3*z-4*y)/d,1600-d};
    return 1;
}
void iso_draw(IsoCanvas *dst,const IsoMesh *mesh,int x,int y,int z,int size,int turn,int stride,int flash){
    draw(0,dst,mesh,x,y,z,size,turn,stride,flash);
}
void iso_perspective(IsoCanvas *dst,const IsoMesh *mesh,int x,int y,int z,int size,int turn,int stride,int flash){
    draw(1,dst,mesh,x,y,z,size,turn,stride,flash);
}
