#include "scenery_internal.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

void scenery_release(Scenery *s){
    if(!s)return;
    if(s->prepared==2)static_discard(s);
    free(s->scratch);s->scratch=NULL;
    s->prepared=0;
    s->cost=(StaticCost){0};
}
void scenery_free(Scenery *s){
    if(!s)return;
    scenery_release(s);
    for(unsigned i=0;i<MAX_MAPS;i++)free(s->images[i].rgb);
    for(unsigned i=0;i<MAX_SURFACES;i++){
        free(s->surfaces[i].coords);
        free(s->surfaces[i].indices);
    }
    free(s);
}
/* DUV1: little-endian u32/IEEE float, as on PC32 and ARM926. */
Scenery *scenery_read(const char *file){
    FILE *f=fopen(file,"rb");
    if(!f)return NULL;
    Scenery *s=calloc(1,sizeof *s);
    uint32_t header[4];
    if(!s||fread(header,4,4,f)!=4||memcmp(header,"DUV1",4)||
       !header[1]||header[1]>MAX_SURFACES||!header[2]||header[2]>MAX_MAPS||
       header[3]>4*1024*1024)goto fail;
    s->count=header[1];s->maps=header[2];
    if(fread(s->eye,4,3,f)!=3||fread(&s->fov,4,1,f)!=1||fread(&s->yaw,4,1,f)!=1||
       !(s->fov>=20&&s->fov<=100)||!isfinite(s->yaw))goto fail;
    for(int i=0;i<3;i++)if(!(fabsf(s->eye[i])<=512))goto fail;
    for(unsigned i=0;i<s->maps;i++){
        Map *t=s->images+i;
        t->rgb=malloc(131072);
        if(!t->rgb||fread(&t->repeat,4,1,f)!=1||t->repeat>1||fread(t->rgb,2,65536,f)!=65536)goto fail;
    }
    for(unsigned i=0;i<s->count;i++){
        Surface *m=s->surfaces+i;
        uint32_t h[3];
        if(fread(h,4,3,f)!=3||!h[0]||h[0]>4096||!h[1]||h[1]%3||h[1]>24576||h[2]>=s->maps)goto fail;
        m->nv=h[0];m->ni=h[1];m->map=h[2];
        m->coords=malloc(m->nv*20);m->indices=malloc(m->ni*2);
        if(!m->coords||!m->indices||fread(m->coords,20,m->nv,f)!=m->nv||
           fread(m->indices,2,m->ni,f)!=m->ni)goto fail;
        for(unsigned k=0;k<m->nv*5;k++)
            if(!(fabsf(m->coords[k])<=(k<m->nv*3?512.f:2.f)))goto fail;
        for(int axis=0;axis<3;axis++){
            float lo=m->coords[axis],hi=lo;
            for(unsigned k=1;k<m->nv;k++){
                float v=m->coords[3*k+axis];
                if(v<lo)lo=v;
                if(v>hi)hi=v;
            }
            m->center[axis]=(lo+hi)*.5f;
            m->half[axis]=(hi-lo)*.5f+.001f;
        }
        for(unsigned k=0;k<m->ni;k++)if(m->indices[k]>=m->nv)goto fail;
    }
    if(ftell(f)!=header[3]||fgetc(f)!=EOF||ferror(f))goto fail;
    fclose(f);return s;
fail:
    fclose(f);scenery_free(s);return NULL;
}
int scenery_prepare(Renderer *r,Scenery *s,int policy){
    if(!r||!s||r->state!=READY||s->prepared||(unsigned)policy>STATIC_REQUIRE_VBO)return 0;
    if(!r->context){
        if(policy==STATIC_REQUIRE_VBO)return 0;
        s->scratch=calloc(1,320*240*4+4096*40);
        if(!s->scratch)return 0;
        s->prepared=1;return 1;
    }
    s->prepared=2;
    if(!static_upload(s,policy)){scenery_release(s);return 0;}
    return 1;
}
// Reject whole off-screen sectors before submitting
// their textured geometry. Use the farthest point for a conservative extent.
static int inView(const Surface *m,const StaticCamera *cam){
    const float *v=cam->view,*p=m->center,*h=m->half;
    float depth=-(v[2]*p[0]+v[6]*p[1]+v[10]*p[2]+v[14]);
    float dz=fabsf(v[2])*h[0]+fabsf(v[6])*h[1]+fabsf(v[10])*h[2];
    float farZ=depth+dz;
    if(farZ<.1f||depth-dz>100.f)return 0;
    float x=v[0]*p[0]+v[8]*p[2]+v[12];
    float dx=fabsf(v[0])*h[0]+fabsf(v[8])*h[2];
    float y=v[1]*p[0]+v[5]*p[1]+v[9]*p[2]+v[13];
    float dy=fabsf(v[1])*h[0]+fabsf(v[5])*h[1]+fabsf(v[9])*h[2];
    return (fabsf(x)-dx)*cam->projection[0]<=farZ &&
           (fabsf(y)-dy)*cam->projection[5]<=farZ;
}
int renderer_draw_scenery(Renderer *r,Scenery *s,const StaticCamera *camera){
    if(!r||!s||!camera||r->state!=MODELS||r->frame.mode==RENDER_STREAM)return 0;
    if(s->prepared!=(r->frame.mode==RENDER_CPU?1:2))return 0;
    for(unsigned i=0;i<s->count;i++){
        s->surfaces[i].visible=inView(s->surfaces+i,camera);
        s->cost.draws+=s->surfaces[i].visible;
    }
    if(s->prepared==1)static_cpu(r->canvas,s,camera);
    else static_gl(s,camera);
    return 1;
}
StaticCost scenery_cost(const Scenery *s){return s->cost;}
void scenery_pitch(StaticCamera *cam,int half_degrees){
    float angle=half_degrees*0.00872664626f;
    float co=cosf(angle),si=sinf(angle);
    for(int i=0;i<16;i+=4){
        float y=cam->view[i+1],z=cam->view[i+2];
        cam->view[i+1]=co*y+si*z;
        cam->view[i+2]=co*z-si*y;
    }
}
void scenery_camera(const Scenery *s,StaticCamera *c,int x,int y,int z,int yaw){
    float a=s->yaw+yaw*0.00872664626f,co=cosf(a),si=sinf(a);
    float px=s->eye[0]+x/256.f,py=s->eye[1]+y/256.f,pz=s->eye[2]+z/256.f;
    float f=1.f/tanf(s->fov*0.00872664626f);
    *c=(StaticCamera){
        {co,0,si,0, 0,1,0,0, -si,0,co,0, -co*px+si*pz,-py,-si*px-co*pz,1},
        {f*.75f,0,0,0, 0,f,0,0, 0,0,-100.1f/99.9f,-1, 0,0,-20.f/99.9f,0}
    };
}
