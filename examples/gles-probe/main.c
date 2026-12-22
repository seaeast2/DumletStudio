// Caanoo standalone GLES 1.1 check. No SDL, CPU renderer or fallback.
#include <GLES/egl.h>
#include <GLES/libogl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

static EGLDisplay display;
static EGLSurface surface;
static NativeWindowType window;
static unsigned frames;

static void query(void){
    EGLint w=-111,h=-222;
    int x=0,y=0;
    int a=eglQuerySurface(display,surface,EGL_WIDTH,&w);
    int b=eglQuerySurface(display,surface,EGL_HEIGHT,&h);
    OS_GetWindowSize(window,&x,&y);
    printf("eglQuerySurface ok=%d,%d size=%dx%d (sentinels -111,-222) GPH=%dx%d\n",a,b,w,h,x,y);
}
static void status(void){
    printf("vendor=%s renderer=%s version=%s swaps=%u\n",
        glGetString(GL_VENDOR),glGetString(GL_RENDERER),glGetString(GL_VERSION),frames);
}
static int commands(void){
    static char line[64];
    static unsigned n;
    char buf[256];
    ssize_t count=read(0,buf,sizeof buf);
    for(ssize_t i=0;i<count;i++){
        if(buf[i]=='\r')continue;
        if(buf[i]!='\n'){if(n<sizeof line-1)line[n++]=buf[i];continue;}
        line[n]=0;n=0;
        if(!strcmp(line,"quit"))return 1;
        if(!strcmp(line,"query"))query();
        else if(!strcmp(line,"status"))status();
        else puts("Commands: status query quit");
    }
    return 0;
}
static int fail(int code,const char *stage){
    fprintf(stderr,"FAIL %d %s EGL=%x\n",code,stage,eglGetError());
    return code;
}
static unsigned millis(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (unsigned)t.tv_sec*1000u+t.tv_nsec/1000000;
}
int main(void){
    setbuf(stdout,NULL);setbuf(stderr,NULL);
    puts("Caanoo GLES probe 1.1");
    OS_InitFakeOS();
    window=OS_CreateWindow();
    if(!window)return fail(10,"window");
    display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if(display==EGL_NO_DISPLAY||!eglInitialize(display,NULL,NULL))return fail(11,"display");
    EGLint attrs[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RED_SIZE,5,EGL_GREEN_SIZE,6,
                    EGL_BLUE_SIZE,5,EGL_DEPTH_SIZE,16,EGL_NONE};
    EGLConfig config;EGLint n=0;
    if(!eglChooseConfig(display,attrs,&config,1,&n)||!n)return fail(12,"config");
    surface=eglCreateWindowSurface(display,config,window,NULL);
    if(surface==EGL_NO_SURFACE)return fail(13,"surface");
    EGLContext ctx=eglCreateContext(display,config,EGL_NO_CONTEXT,NULL);
    if(ctx==EGL_NO_CONTEXT||!eglMakeCurrent(display,surface,surface,ctx))return fail(14,"context");
    int w=0,h=0;
    OS_GetWindowSize(window,&w,&h);
    query();status();
    if(w!=320||h!=240)return fail(15,"GPH size");
    glViewport(0,0,w,h);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glOrthox(-160*65536,160*65536,-120*65536,120*65536,-65536,65536);
    glMatrixMode(GL_MODELVIEW);
    static const GLshort xy[]={0,89,-78,-52,78,-52};
    static const GLubyte rgba[]={255,50,60,255,40,255,100,255,60,110,255,255};
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(2,GL_SHORT,0,xy);glColorPointer(4,GL_UNSIGNED_BYTE,0,rgba);
    glShadeModel(GL_SMOOTH);glClearColorx(1800,3500,8500,65536);
    int debug=getenv("DUMLET_DEBUG")!=NULL;
    if(debug&&fcntl(0,F_SETFL,O_NONBLOCK)<0)return 18;
    unsigned start=millis();
    do{
        glClear(GL_COLOR_BUFFER_BIT);
        glLoadIdentity();glRotatex(((millis()-start)/10%360)*65536,0,0,65536);
        glDrawArrays(GL_TRIANGLES,0,3);
        GLenum error=glGetError();
        if(error){fprintf(stderr,"FAIL 16 GL=%x\n",error);return 16;}
        if(!eglSwapBuffers(display,surface))return fail(17,"swap");
        if(++frames==1)puts("First swap OK");
        if(debug&&!(frames%100))status();
        if(debug&&commands())break;
        usleep(20000);
    }while(millis()-start<(debug?60000u:10000u));
    status();
    puts("Stopping EGL");
    if(!eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT))return fail(19,"unbind");
    puts("Unbound");
    if(!eglDestroyContext(display,ctx))return fail(20,"destroy context");
    puts("Context released");
    if(!eglDestroySurface(display,surface))return fail(21,"destroy surface");
    puts("Surface released");
    if(!eglTerminate(display))return fail(22,"terminate");
    puts("EGL terminated");
    return 0;
}
