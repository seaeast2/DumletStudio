#include "gles.h"
#include <GLES/gl.h>
#ifdef _CAANOO_
#include <GLES/egl.h>
#include <GLES/libogl.h>
#else
#include <EGL/egl.h>
#endif
#include <stdlib.h>
#include <string.h>

#define F 65536
static EGLDisplay display=EGL_NO_DISPLAY;
static EGLSurface surface=EGL_NO_SURFACE;
static EGLContext context=EGL_NO_CONTEXT;
static GLuint tex[2];
static uint16_t overlay[320*240];
static const int sine[]={0,49,91,118,128,118,91,49,0,-49,-91,-118,-128,-118,-91,-49};

static void release_geometry(void);
void iso_gl_close(void){
    release_geometry();
    if(display==EGL_NO_DISPLAY)return;
    if(tex[0])glDeleteTextures(2,tex);
    tex[0]=tex[1]=0;
    eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);
    if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);
    eglTerminate(display);
    display=EGL_NO_DISPLAY;context=EGL_NO_CONTEXT;surface=EGL_NO_SURFACE;
}
int iso_gl_open(void){
    EGLConfig config; EGLint n=0,w=0,h=0;
#ifdef _CAANOO_
    OS_InitFakeOS();
    NativeWindowType window=OS_CreateWindow();
    if(!window)return 0;
    EGLint type=EGL_WINDOW_BIT;
#else
    /* Linux preview renders offscreen, then passes pixels back to SDL 1.2. */
    setenv("EGL_PLATFORM","surfaceless",0);
    EGLint type=EGL_PBUFFER_BIT;
#endif
    EGLint attrs[]={EGL_SURFACE_TYPE,type,EGL_RED_SIZE,5,EGL_GREEN_SIZE,6,EGL_BLUE_SIZE,5,
                    EGL_DEPTH_SIZE,16,EGL_NONE};
    display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if(display==EGL_NO_DISPLAY || !eglInitialize(display,NULL,NULL) ||
       !eglChooseConfig(display,attrs,&config,1,&n) || !n)goto fail;
#ifdef _CAANOO_
    surface=eglCreateWindowSurface(display,config,window,NULL);
#else
    EGLint dims[]={EGL_WIDTH,320,EGL_HEIGHT,240,EGL_NONE};
    surface=eglCreatePbufferSurface(display,config,dims);
#endif
    if(surface==EGL_NO_SURFACE)goto fail;
    context=eglCreateContext(display,config,EGL_NO_CONTEXT,NULL);
    if(context==EGL_NO_CONTEXT || !eglMakeCurrent(display,surface,surface,context))goto fail;
    eglQuerySurface(display,surface,EGL_WIDTH,&w);
    eglQuerySurface(display,surface,EGL_HEIGHT,&h);
    if(w!=320 || h!=240)goto fail;
    glViewport(0,0,w,h);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glOrthox(0,320*F,240*F,0,-1024*F,1024*F);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glEnableClientState(GL_VERTEX_ARRAY);
    glDepthFunc(GL_LEQUAL);
    glGenTextures(2,tex);
    for(int i=0;i<2;i++){
        glBindTexture(GL_TEXTURE_2D,tex[i]);
        glTexParameterx(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameterx(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D,0,i?GL_RGBA:GL_RGB,512,256,0,i?GL_RGBA:GL_RGB,
                     i?GL_UNSIGNED_SHORT_5_5_5_1:GL_UNSIGNED_SHORT_5_6_5,NULL);
    }
    if(glGetError()!=GL_NO_ERROR)goto fail;
    fprintf(stderr,"Studio: %s / %s\n",glGetString(GL_VERSION),glGetString(GL_RENDERER));
    return 1;
fail:
    fprintf(stderr,"Studio: EGL init failed (%x)\n",eglGetError());
    iso_gl_close();return 0;
}
static void layer(int front,const void *pixels){
    static const GLshort xy[]={0,0,320,0,0,240,320,240};
    static const GLfixed uv[]={0,0,40960,0,0,61440,40960,61440};
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glOrthox(0,320*F,240*F,0,-1024*F,1024*F);
    glMatrixMode(GL_MODELVIEW);
    glDisable(GL_DEPTH_TEST);glDisableClientState(GL_COLOR_ARRAY);
    glColor4x(F,F,F,F);glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);glLoadIdentity();
    glBindTexture(GL_TEXTURE_2D,tex[front]);
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,320,240,front?GL_RGBA:GL_RGB,
                    front?GL_UNSIGNED_SHORT_5_5_5_1:GL_UNSIGNED_SHORT_5_6_5,pixels);
    glVertexPointer(2,GL_SHORT,0,xy);glTexCoordPointer(2,GL_FIXED,0,uv);
    if(front){glAlphaFuncx(GL_GREATER,0);glEnable(GL_ALPHA_TEST);}
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    glDisable(GL_ALPHA_TEST);glDisableClientState(GL_TEXTURE_COORD_ARRAY);glDisable(GL_TEXTURE_2D);
}
void iso_gl_begin(IsoCanvas *canvas){
    /* Camera maps y up, z toward the player. Match the software projection. */
    static const GLfixed view[]={F,0,0,0, 0,-49152,40960,0, 0,40960,49152,0, 0,0,0,F};
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    layer(0,canvas->rgb);
    glEnable(GL_DEPTH_TEST);glEnableClientState(GL_COLOR_ARRAY);
    glLoadMatrixx(view);
    for(int y=0;y<240;y++)for(int x=0;x<320;x++)canvas->rgb[y][x]=ISO_CLEAR_KEY;
}
void iso_gl_perspective(void){
    /* Fixed eye at (0,192,256), looking at the local origin. */
    static const GLfixed view[]={F,0,0,0, 0,52429,39322,0, 0,-39322,52429,0, 0,0,-320*F,F};
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glFrustumx(-20*F,20*F,-15*F,15*F,40*F,640*F);
    glMatrixMode(GL_MODELVIEW);glLoadMatrixx(view);
}
/* Cache immutable, indexed RGB flat-shaded vertices in bounded client RAM.
   One position with two face colors generates two GL vertices. No texture
   RAM or buffer-object extension is required on Common-Lite drivers. */
typedef struct {GLshort x,y,z,pad; GLubyte r,g,b,a;} Vertex;
typedef struct {
    const IsoMesh *mesh;
    Vertex *v;
    GLushort *index;
    unsigned count;
} Geometry;
enum { CACHE_MAX=64, CACHE_BYTES=1024*1024, INDEX_MAX=4096*3 };
static Geometry store[CACHE_MAX];
static unsigned stored,geometryBytes;
static Vertex batch[INDEX_MAX];
static GLushort linked[INDEX_MAX];
static GLushort elements[INDEX_MAX];

static void release_geometry(void){
    while(stored)free(store[--stored].v);
    geometryBytes=0;
}
unsigned iso_gl_cache_bytes(void){return geometryBytes;}

static Vertex colored(IsoPoint v,unsigned col){
    Vertex out={v.x,v.y,v.z,0,(col>>8)&248,(col>>3)&252,(col&31)*8,255};
    return out;
}
static Geometry *get_geometry(const IsoMesh *m){
    for(unsigned i=0;i<stored;i++)if(store[i].mesh==m)return store+i;
    if(stored>=CACHE_MAX || !m->nf || m->nf>4096 || m->nv>1024)return NULL;
    GLushort head[1024];
    memset(head,0xff,sizeof head);
    unsigned count=0;
    for(unsigned i=0;i<m->nf;i++){
        IsoFace face=m->f[i];
        uint16_t ids[]={face.a,face.b,face.c};
        for(int j=0;j<3;j++){
            unsigned id=ids[j];
            GLushort key=head[id];
            while(key!=65535 && (uint16_t)batch[key].pad!=face.color)key=linked[key];
            if(key==65535){
                key=count++;
                linked[key]=head[id];head[id]=key;
                batch[key]=colored(m->v[id],face.color);
                batch[key].pad=(GLshort)face.color;
            }
            elements[i*3+j]=key;
        }
    }
    size_t bytes=sizeof(Vertex)*count+sizeof(GLushort)*m->nf*3;
    if(bytes>CACHE_BYTES-geometryBytes)return NULL;
    Vertex *buf=malloc(bytes);
    if(!buf)return NULL;
    GLushort *idx=(GLushort *)(buf+count);
    memcpy(buf,batch,sizeof *buf*count);
    memcpy(idx,elements,sizeof *idx*m->nf*3);
    geometryBytes+=bytes;
    store[stored]=(Geometry){m,buf,idx,count};
    return &store[stored++];
}

static void draw_mesh(const IsoMesh *m,const IsoPoint *dynamic,int x,int y,int z,int size,int turn,int stride,int flash){
    const int s=sine[turn&15],c=sine[(turn+4)&15];
    const GLfixed model[]={c*size*4,0,-s*size*4,0, 0,size*512,0,0,
                           s*size*4,0,c*size*4,0, x*F,y*F,z*F,F};
    if(!m->nf || m->nf>4096)return;
    Geometry *g=dynamic?NULL:get_geometry(m);
    const Vertex *v=batch;
    if(g && !stride)v=g->v;
    else if(g){
        for(unsigned i=0;i<g->count;i++){
            Vertex q=g->v[i];
            if(q.y<48)q.z+=(q.x<0?-stride:stride)*(48-q.y)/48;
            batch[i]=q;
        }
    }else{
        for(unsigned i=0;i<m->nf;i++){
            IsoFace face=m->f[i];
            uint16_t ids[]={face.a,face.b,face.c};
            for(int j=0;j<3;j++){
                IsoPoint q=(dynamic?dynamic:m->v)[ids[j]];
                if(q.y<48)q.z+=(q.x<0?-stride:stride)*(48-q.y)/48;
                batch[i*3+j]=colored(q,face.color);
            }
        }
    }
    glPushMatrix();glMultMatrixx(model);
    glVertexPointer(3,GL_SHORT,sizeof(Vertex),v);
    if(flash){glDisableClientState(GL_COLOR_ARRAY);glColor4x(F,F,F,F);}
    else glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(Vertex),&v->r);
    if(g)glDrawElements(GL_TRIANGLES,m->nf*3,GL_UNSIGNED_SHORT,g->index);
    else glDrawArrays(GL_TRIANGLES,0,m->nf*3);
    if(flash)glEnableClientState(GL_COLOR_ARRAY);
    glPopMatrix();
}
int iso_gl_end(IsoCanvas *canvas){
    for(int y=0;y<240;y++)for(int x=0;x<320;x++){
        unsigned c=canvas->rgb[y][x];
        overlay[320*y+x]=c==ISO_CLEAR_KEY?0:(c&0xffc0)|((c&31)<<1)|1;
    }
    layer(1,overlay);
#ifdef _CAANOO_
    return glGetError()==GL_NO_ERROR && eglSwapBuffers(display,surface);
#else
    static unsigned char rgba[240][320][4];
    glReadPixels(0,0,320,240,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    for(int y=0;y<240;y++)for(int x=0;x<320;x++){
        unsigned char *c=rgba[239-y][x];
        canvas->rgb[y][x]=((c[0]&248)<<8)|((c[1]&252)<<3)|(c[2]>>3);
    }
    return glGetError()==GL_NO_ERROR;
#endif
}

void iso_gl_mesh(const IsoMesh *m,int x,int y,int z,int size,int turn,int stride,int flash){
    draw_mesh(m,NULL,x,y,z,size,turn,stride,flash);
}
void iso_gl_dynamic(const IsoMesh *m,const IsoPoint *points,int x,int y,int z,int size,int turn,int flash){
    draw_mesh(m,points,x,y,z,size,turn,0,flash);
}

// Between the perspective mesh pass and the HUD. Both use the vertex array.
// Preserve depth testing against opaque meshes but never occlude later draws.
void iso_gl_particles(const IsoFxVertex *v,int alpha,int add){
    if(!alpha&&!add)return;
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glVertexPointer(3,GL_FIXED,sizeof *v,v);
    glColorPointer(4,GL_UNSIGNED_BYTE,sizeof *v,&v->r);
    if(alpha){
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLES,0,alpha);
    }
    if(add){
        glBlendFunc(GL_SRC_ALPHA,GL_ONE);
        glDrawArrays(GL_TRIANGLES,alpha,add);
    }
    glBlendFunc(GL_ONE,GL_ZERO);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}

// Per-instance face colors are transient. Never cache the scratch mesh address.
void iso_gl_transient(const IsoMesh *m,int x,int y,int z,int size,int turn,int stride,int flash){
    draw_mesh(m,m->v,x,y,z,size,turn,stride,flash);
}
