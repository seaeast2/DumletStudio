#include "gles.h"
#include "render_metrics.h"
#include <GLES/gl.h>
#ifdef _CAANOO_
#include <GLES/egl.h>
#include <GLES/libogl.h>
#else
#include <EGL/egl.h>
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define F 65536
static IsoMeshCost meshCost;
static EGLDisplay display=EGL_NO_DISPLAY;
static EGLSurface surface=EGL_NO_SURFACE;
static EGLContext context=EGL_NO_CONTEXT;
static GLuint tex[2];
static uint16_t overlay[320*240];
#if defined(_CAANOO_) || defined(ISO_TEST_DIRTY_HUD)
static int hudValid;
/* Keep the previous HUD so erasing a projectile also updates its old pixels.
   ES 1.1 lacks row stride for uploads. Repack at most one strip at a time. */
static void updateHud(const uint16_t *pixels){
    static uint16_t previous[240][320],strip[16*320];
    if(!hudValid){
        METRIC(renderMetrics.uploads+=320*240*2);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,320,240,GL_RGBA,GL_UNSIGNED_SHORT_5_5_5_1,pixels);
        memcpy(previous,pixels,sizeof previous);
        hudValid=1;
        return;
    }
    for(int y=0;y<240;y+=16){
        int left=320,right=0;
        for(int x=0;x<320;x+=32){
            for(int j=0;j<16;j++){
                if(memcmp(previous[y+j]+x,pixels+(y+j)*320+x,32*sizeof *pixels)){
                    if(x<left)left=x;
                    right=x+32;
                    break;
                }
            }
        }
        if(!right)continue;
        int width=right-left;
        METRIC(renderMetrics.uploads+=width*16*2);
        for(int j=0;j<16;j++){
            const uint16_t *row=pixels+(y+j)*320+left;
            memcpy(previous[y+j]+left,row,width*sizeof *pixels);
            if(width!=320)memcpy(strip+j*width,row,width*sizeof *pixels);
        }
        glTexSubImage2D(GL_TEXTURE_2D,0,left,y,width,16,GL_RGBA,GL_UNSIGNED_SHORT_5_5_5_1,
                        width==320?pixels+y*320:strip);
    }
}
#endif

static void release_geometry(void);
void iso_gl_close(void){
    iso_gl_discard();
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
    const char *stage="display";
    GLenum error=GL_NO_ERROR;
#ifdef _CAANOO_
    OS_InitFakeOS();
    NativeWindowType window=OS_CreateWindow();
    if(!window){fprintf(stderr,"Studio: OS_CreateWindow failed\n");return 0;}
    EGLint type=EGL_WINDOW_BIT;
#else
    /* Linux preview renders offscreen, then passes pixels back to SDL 1.2. */
    setenv("EGL_PLATFORM","surfaceless",0);
    EGLint type=EGL_PBUFFER_BIT;
#endif
    EGLint attrs[]={EGL_SURFACE_TYPE,type,EGL_RED_SIZE,5,EGL_GREEN_SIZE,6,EGL_BLUE_SIZE,5,
                    EGL_DEPTH_SIZE,16,EGL_NONE};
    display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if(display==EGL_NO_DISPLAY)goto fail;
    stage="initialize";
    if(!eglInitialize(display,NULL,NULL))goto fail;
    stage="config";
    if(!eglChooseConfig(display,attrs,&config,1,&n)||!n)goto fail;
    stage="surface";
#ifdef _CAANOO_
    surface=eglCreateWindowSurface(display,config,window,NULL);
#else
    EGLint dims[]={EGL_WIDTH,320,EGL_HEIGHT,240,EGL_NONE};
    surface=eglCreatePbufferSurface(display,config,dims);
#endif
    if(surface==EGL_NO_SURFACE)goto fail;
    stage="context";
    context=eglCreateContext(display,config,EGL_NO_CONTEXT,NULL);
    if(context==EGL_NO_CONTEXT)goto fail;
    stage="make_current";
    if(!eglMakeCurrent(display,surface,surface,context))goto fail;
    stage="size";
#ifdef _CAANOO_
    /* The GPH EGL driver can create a usable window without returning its
       dimensions via eglQuerySurface. Query the native window instead. */
    int nativeWidth=0,nativeHeight=0;
    OS_GetWindowSize(window,&nativeWidth,&nativeHeight);
    w=nativeWidth;h=nativeHeight;
#else
    if(!eglQuerySurface(display,surface,EGL_WIDTH,&w) ||
       !eglQuerySurface(display,surface,EGL_HEIGHT,&h))goto fail;
#endif
    if(w!=320 || h!=240)goto fail;
    stage="gl_setup";
    glViewport(0,0,w,h);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glOrthox(0,320*F,240*F,0,-1024*F,1024*F);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glEnableClientState(GL_VERTEX_ARRAY);
    glDepthFunc(GL_LEQUAL);
#if defined(_CAANOO_) || defined(ISO_TEST_DIRTY_HUD)
    hudValid=0;
#endif
    glGenTextures(2,tex);
    for(int i=0;i<2;i++){
        glBindTexture(GL_TEXTURE_2D,tex[i]);
        glTexParameterx(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameterx(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D,0,i?GL_RGBA:GL_RGB,512,256,0,i?GL_RGBA:GL_RGB,
                     i?GL_UNSIGNED_SHORT_5_5_5_1:GL_UNSIGNED_SHORT_5_6_5,NULL);
    }
    error=glGetError();
    if(error!=GL_NO_ERROR)goto fail;
    fprintf(stderr,"Studio: %s / %s\n",glGetString(GL_VERSION),glGetString(GL_RENDERER));
    fprintf(stderr,"Studio: vendor=%s size=%dx%d\n",glGetString(GL_VENDOR),w,h);
    return 1;
fail:
    fprintf(stderr,"Studio: EGL init failed stage=%s size=%dx%d egl=%x gl=%x\n",stage,w,h,eglGetError(),error);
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
#if defined(_CAANOO_) || defined(ISO_TEST_DIRTY_HUD)
    if(front)updateHud(pixels);
    else
#endif
    {
        METRIC(renderMetrics.uploads+=320*240*2);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,320,240,front?GL_RGBA:GL_RGB,
                        front?GL_UNSIGNED_SHORT_5_5_5_1:GL_UNSIGNED_SHORT_5_6_5,pixels);
    }
    glVertexPointer(2,GL_SHORT,0,xy);glTexCoordPointer(2,GL_FIXED,0,uv);
    if(front){glAlphaFuncx(GL_GREATER,0);glEnable(GL_ALPHA_TEST);}
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    glDisable(GL_ALPHA_TEST);glDisableClientState(GL_TEXTURE_COORD_ARRAY);glDisable(GL_TEXTURE_2D);
}
void iso_gl_begin(IsoCanvas *canvas){
    meshCost=(IsoMeshCost){0};
    /* Camera maps y up, z toward the player. Match the software projection. */
    static const GLfixed view[]={F,0,0,0, 0,-49152,40960,0, 0,40960,49152,0, 0,0,0,F};
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    layer(0,canvas->rgb);
    glEnable(GL_DEPTH_TEST);glEnableClientState(GL_COLOR_ARRAY);
    glLoadMatrixx(view);
    for(int y=0;y<240;y++)for(int x=0;x<320;x++)canvas->rgb[y][x]=ISO_CLEAR_KEY;
}
void iso_gl_perspective(void){
    const IsoCamera *cam=iso_camera_get();
    if(cam && cam->active){
        float deg=(float)3.14159265f/180.0f;
        float yr=(float)cam->yaw*0.5f*deg;
        float pr=(float)cam->pitch*0.5f*deg;
        float cy=cosf(yr),sy=sinf(yr),cp=cosf(pr),sp=sinf(pr);
        float m00=cy,    m01=0,   m02=-sy;
        float m10=sp*sy, m11=cp,  m12=sp*cy;
        float m20=cp*sy, m21=-sp, m22=cp*cy;
        float ex=(float)cam->x,ey=(float)cam->y,ez=(float)cam->z;
        float tx=-(m00*ex+m01*ey+m02*ez);
        float ty=-(m10*ex+m11*ey+m12*ez);
        float tz=-(m20*ex+m21*ey+m22*ez);
        GLfixed view[]={
            (GLfixed)(m00*F),(GLfixed)(m10*F),(GLfixed)(m20*F),0,
            (GLfixed)(m01*F),(GLfixed)(m11*F),(GLfixed)(m21*F),0,
            (GLfixed)(m02*F),(GLfixed)(m12*F),(GLfixed)(m22*F),0,
            (GLfixed)(tx*F), (GLfixed)(ty*F), (GLfixed)(tz*F), F
        };
        float near_z=(float)cam->near_z;
        float far_z=(float)cam->far_z;
        float top=near_z*tanf((float)cam->fov_y*0.5f*deg);
        float right=top*(320.0f/240.0f);
        glMatrixMode(GL_PROJECTION);glLoadIdentity();
        glFrustumx((GLfixed)(-right*F),(GLfixed)(right*F),(GLfixed)(-top*F),(GLfixed)(top*F),
                   (GLfixed)(near_z*F),(GLfixed)(far_z*F));
        glMatrixMode(GL_MODELVIEW);glLoadMatrixx(view);
        return;
    }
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
enum { CACHE_MAX=64, CACHE_BYTES=1024*1024, INDEX_MAX=ISO_FACE_LIMIT*3 };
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
    if(stored>=CACHE_MAX || !m->nf || m->nf>ISO_FACE_LIMIT || m->nv>ISO_VERTEX_LIMIT)return NULL;
    static GLushort head[ISO_VERTEX_LIMIT];
    memset(head,0xff,m->nv*sizeof *head);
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

// A flat triangle takes its color from its final vertex. Positions a and b
// can always refer to the original vertices. Duplicate c only on collision.
typedef struct {GLfixed x,y,z;uint32_t rgba;} WorldPoint;
// A single flush must leave space for a whole mesh plus one copy per face.
enum { WORLD_MAX=ISO_VERTEX_LIMIT+ISO_FACE_LIMIT };
static WorldPoint worldPoints[WORLD_MAX];
static unsigned worldCount,indexCount;
static int meshPath;
void iso_gl_discard(void){
    indexCount=worldCount=0;
    meshPath=ISO_MESH_STANDARD;
    meshCost=(IsoMeshCost){0};
}
static void flushWorld(void){
    if(!indexCount)return;
#ifdef STUDIO_METRICS
    unsigned begin=render_us();
#endif
    glShadeModel(GL_FLAT);
    glVertexPointer(3,GL_FIXED,sizeof *worldPoints,worldPoints);
    glColorPointer(4,GL_UNSIGNED_BYTE,sizeof *worldPoints,&worldPoints[0].rgba);
#ifdef STUDIO_METRICS
    unsigned submit=render_us();
#endif
    glDrawElements(GL_TRIANGLES,indexCount,GL_UNSIGNED_SHORT,elements);
    METRIC(renderMetrics.driver+=render_us()-submit);
    glShadeModel(GL_SMOOTH);
    METRIC(renderMetrics.flush+=render_us()-begin);
    meshCost.draws++;
    worldCount=indexCount=0;
}
void iso_gl_mesh_path(int path){
    flushWorld();
    meshPath=path;
}
IsoMeshCost iso_gl_mesh_cost(void){return meshCost;}

static void compactMesh(const IsoMesh *m,const IsoPoint *points,int x,int y,int z,
                        int size,int turn,int stride,int flash,const GLfixed *model){
    int merged=meshPath==ISO_MESH_MERGED;
    if(indexCount+3*m->nf>INDEX_MAX||worldCount+m->nv+m->nf>WORLD_MAX)flushWorld();
#ifdef STUDIO_METRICS
    unsigned tx=render_us();
#endif
    unsigned count=m->nv;
    int s0,c0;
    iso_turn_sc(turn,&s0,&c0);
    int sn=s0*size*4,cs=c0*size*4;
    WorldPoint *out=worldPoints+worldCount;
    for(unsigned i=0;i<m->nv;i++){
        IsoPoint p=points[i];
        if(stride&&p.y<48)p.z+=(p.x<0?-stride:stride)*(48-p.y)/48;
        if(merged){
            out[i]=(WorldPoint){x*F+p.x*cs+p.z*sn,y*F+p.y*size*512,z*F+p.z*cs-p.x*sn,0};
        }else batch[i]=(Vertex){p.x,p.y,p.z,0,0,0,0,0};
    }
#ifdef STUDIO_METRICS
    unsigned ix=render_us();
    renderMetrics.xform+=ix-tx;
#endif
    GLushort *idx=elements+indexCount;
    if(merged){
        /* GL_FLAT takes the last vertex color. Matching colors share that vertex.
           The supported PC32 and ARM targets both store RGBA little-endian. */
        for(unsigned i=0;i<m->nf;i++){
            IsoFace f=m->f[i];
            unsigned c=f.c,col=f.color;
            uint32_t color=flash?0xffffffffu:0xff000000u|((col&31)<<19)|((col&2016)<<5)|(col>>8&248);
            if(out[c].rgba!=color){
                if(out[c].rgba){out[count]=out[c];c=count++;}
                out[c].rgba=color;
            }
            *idx++=worldCount+f.a;*idx++=worldCount+f.b;*idx++=worldCount+c;
        }
    }else{
        for(unsigned i=0;i<m->nf;i++){
            IsoFace f=m->f[i];
            unsigned c=f.c,col=f.color;
            if(batch[c].a){batch[count]=batch[c];c=count++;}
            batch[c].r=flash?255:(col>>8)&248;
            batch[c].g=flash?255:(col>>3)&252;
            batch[c].b=flash?255:(col&31)*8;
            batch[c].a=255;
            *idx++=f.a;*idx++=f.b;*idx++=c;
        }
    }
    METRIC(renderMetrics.index+=render_us()-ix);
    meshCost.vertices+=count;
    if(merged){worldCount+=count;indexCount+=3*m->nf;return;}
    glPushMatrix();glMultMatrixx(model);
    glShadeModel(GL_FLAT);
    glVertexPointer(3,GL_SHORT,sizeof *batch,batch);
    glColorPointer(4,GL_UNSIGNED_BYTE,sizeof *batch,&batch[0].r);
    glDrawElements(GL_TRIANGLES,3*m->nf,GL_UNSIGNED_SHORT,elements);
    glShadeModel(GL_SMOOTH);
    glPopMatrix();
    meshCost.draws++;
}

static void draw_mesh(const IsoMesh *m,const IsoPoint *dynamic,int x,int y,int z,int size,int turn,int stride,int flash){
    METRIC(renderMetrics.meshes++);
    int s,c;
    iso_turn_sc(turn,&s,&c);
    const GLfixed model[]={c*size*4,0,-s*size*4,0, 0,size*512,0,0,
                           s*size*4,0,c*size*4,0, x*F,y*F,z*F,F};
    if(!m->nf || m->nf>ISO_FACE_LIMIT || m->nv>ISO_VERTEX_LIMIT)return;
    if(meshPath){
        compactMesh(m,dynamic?dynamic:m->v,x,y,z,size,turn,stride,flash,model);
        return;
    }
    flushWorld();
    Geometry *g=dynamic?NULL:get_geometry(m);
    meshCost.vertices+=g?g->count:3*m->nf;meshCost.draws++;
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
    flushWorld();
    for(int y=0;y<240;y++)for(int x=0;x<320;x++){
        unsigned c=canvas->rgb[y][x];
        overlay[320*y+x]=c==ISO_CLEAR_KEY?0:(c&0xffc0)|((c&31)<<1)|1;
    }
    layer(1,overlay);
    return iso_gl_present(canvas);
}
int iso_gl_present(IsoCanvas *canvas){
    flushWorld();
#ifdef STUDIO_METRICS
    unsigned start=render_us();
#endif
#ifdef _CAANOO_
    (void)canvas;
    GLenum error=glGetError();
    if(error!=GL_NO_ERROR){fprintf(stderr,"Studio: GL submit failed (%x)\n",error);return 0;}
    int ok=eglSwapBuffers(display,surface);
    if(!ok)fprintf(stderr,"Studio: EGL swap failed (%x)\n",eglGetError());
    METRIC(renderMetrics.swaps+=ok;renderMetrics.output+=render_us()-start);
    return ok;
#else
    static unsigned char rgba[240][320][4];
    glReadPixels(0,0,320,240,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    for(int y=0;y<240;y++)for(int x=0;x<320;x++){
        unsigned char *c=rgba[239-y][x];
        canvas->rgb[y][x]=((c[0]&248)<<8)|((c[1]&252)<<3)|(c[2]>>3);
    }
    METRIC(renderMetrics.reads++;renderMetrics.output+=render_us()-start);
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
    flushWorld();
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

// Native 16-bit textures. The caller owns each name until iso_gl_release.
unsigned iso_gl_texture(int w,int h,int alpha,const uint16_t *data){
    METRIC(if(data)renderMetrics.uploads+=w*h*2);
    GLuint id=0;
    GLenum format=alpha?GL_RGBA:GL_RGB;
    glGenTextures(1,&id);
    glBindTexture(GL_TEXTURE_2D,id);
    glTexParameterx(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameterx(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,format,
                 alpha?GL_UNSIGNED_SHORT_4_4_4_4:GL_UNSIGNED_SHORT_5_6_5,data);
    return id;
}
void iso_gl_patch(unsigned texture,int x,int y,int w,int h,int alpha,const uint16_t *data){
    METRIC(renderMetrics.uploads+=w*h*2);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexSubImage2D(GL_TEXTURE_2D,0,x,y,w,h,alpha?GL_RGBA:GL_RGB,
                    alpha?GL_UNSIGNED_SHORT_4_4_4_4:GL_UNSIGNED_SHORT_5_6_5,data);
}
void iso_gl_release(unsigned texture){
    GLuint id=texture;
    if(id)glDeleteTextures(1,&id);
}
void iso_gl_clear(void){
    flushWorld();meshCost=(IsoMeshCost){0};
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
}
static void screenView(void){
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glOrthox(0,320*F,240*F,0,-1024*F,1024*F);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
}
void iso_gl_models(int perspective){
    flushWorld();
    static const GLfixed view[]={F,0,0,0, 0,-49152,40960,0, 0,40960,49152,0, 0,0,0,F};
    if(perspective)iso_gl_perspective();
    else {screenView();glLoadMatrixx(view);}
    glEnable(GL_DEPTH_TEST);glEnableClientState(GL_COLOR_ARRAY);
}
void iso_gl_quads(unsigned texture,const IsoQuadVertex *v,unsigned count,int world,int blend){
    flushWorld();
    static GLushort idx[ISO_BATCH_QUADS*6];
    static int ready;
    if(!count||count>ISO_BATCH_QUADS)return;
    if(!ready){
        for(int i=0;i<ISO_BATCH_QUADS;i++){
            GLushort *q=idx+6*i;
            q[0]=4*i;q[1]=4*i+1;q[2]=4*i+2;
            q[3]=4*i+2;q[4]=4*i+1;q[5]=4*i+3;
        }
        ready=1;
    }
    if(!world)screenView();
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,texture);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3,GL_SHORT,sizeof *v,v);
    glTexCoordPointer(2,GL_FIXED,sizeof *v,&v->u);
    glColorPointer(4,GL_UNSIGNED_BYTE,sizeof *v,&v->r);
    if(blend){
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,blend==ISO_ADD?GL_ONE:GL_ONE_MINUS_SRC_ALPHA);
    }
    glDrawElements(GL_TRIANGLES,count*6,GL_UNSIGNED_SHORT,idx);
    if(blend){glBlendFunc(GL_ONE,GL_ZERO);glDisable(GL_BLEND);}
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisable(GL_TEXTURE_2D);
}
