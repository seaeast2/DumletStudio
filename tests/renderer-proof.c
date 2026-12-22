// Link only into the diagnostic player. In resident MERGED mode all models
// are indexed with depth enabled. Layer quads disable depth. Particles use arrays.
#include "../runtime/iso/iso.h"
#include <GLES/gl.h>
#include <string.h>

static int depth,frame;
static unsigned models,indices,layers,cpu;
extern void __real_glEnable(GLenum);
extern void __real_glDisable(GLenum);
extern void __real_glDrawElements(GLenum,GLsizei,GLenum,const void *);
void __wrap_glEnable(GLenum cap){
    if(cap==GL_DEPTH_TEST)depth=1;
    __real_glEnable(cap);
}
void __wrap_glDisable(GLenum cap){
    if(cap==GL_DEPTH_TEST)depth=0;
    __real_glDisable(cap);
}
void __wrap_glDrawElements(GLenum mode,GLsizei count,GLenum type,const void *data){
    if(depth){
        indices+=count;
        if(frame%2)return;
        models++;
    }else layers++;
    __real_glDrawElements(mode,count,type,data);
}
#define COUNT_CPU(fn) \
extern void __real_##fn(IsoCanvas*,const IsoMesh*,int,int,int,int,int,int,int); \
void __wrap_##fn(IsoCanvas*c,const IsoMesh*m,int x,int y,int z,int s,int t,int d,int f){ \
    cpu++;__real_##fn(c,m,x,y,z,s,t,d,f); \
}
COUNT_CPU(iso_draw)
COUNT_CPU(iso_perspective)

// Pair identical poses with default, disabled and enabled dithering.
// The readback and state changes are confined to this test executable.
extern void __real_iso_gl_clear(void);
void __wrap_iso_gl_clear(void){
    if(frame>=2){
        if(frame%4==2)glDisable(GL_DITHER);
        if(frame%4==0)glEnable(GL_DITHER);
    }
    __real_iso_gl_clear();
}
static int sample_pixels(void){
    static uint32_t first[320*240],pixels[320*240];
    GLint r=-1,g=-1,b=-1,samples=-1;
    glGetIntegerv(GL_RED_BITS,&r);
    glGetIntegerv(GL_GREEN_BITS,&g);
    glGetIntegerv(GL_BLUE_BITS,&b);
    glGetIntegerv(GL_SAMPLES,&samples);
    int enabled=glIsEnabled(GL_DITHER);
    unsigned state_error=glGetError();
    memset(pixels,0xa5,sizeof pixels);
    glReadPixels(0,0,320,240,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    unsigned error=glGetError(),changed=0,written=0;
    if(!frame)memcpy(first,pixels,sizeof first);
    for(int i=0;i<320*240;i++){
        changed+=((pixels[i]^first[i])&0xffffff)!=0;
        written+=pixels[i]!=0xa5a5a5a5;
    }
    fprintf(stderr,"pixels frame=%d dither=%d rgb=%d/%d/%d samples=%d state_error=%x read_error=%x written=%u changed_vs_first=%u\n",
            frame,enabled,r,g,b,samples,state_error,error,written,changed);
    return !state_error&&!error&&written==320*240;
}
extern int __real_iso_gl_present(IsoCanvas*);
int __wrap_iso_gl_present(IsoCanvas *c){
    int valid=sample_pixels();
    int ok=__real_iso_gl_present(c);
    fprintf(stderr,"proof frame=%d GL_RENDERER=%s GL_VERSION=%s indices=%u glDrawElements_models=%u layer_calls=%u cpu_meshes=%u output=%d\n",
            frame,glGetString(GL_RENDERER),glGetString(GL_VERSION),indices,models,layers,cpu,ok);
    if(!valid||!indices||!layers||cpu||(!models)!=(frame%2))return 0;
#ifndef _CAANOO_
    char name[32];
    snprintf(name,sizeof name,"proof-%d.rgb565",frame);
    FILE *file=fopen(name,"wb");
    if(!file)return 0;
    fwrite(c->rgb,1,sizeof c->rgb,file);
    fclose(file);
#endif
    frame++;
    models=layers=indices=cpu=0;
    return ok;
}
