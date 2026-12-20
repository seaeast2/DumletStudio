#include "gles.h"
#include "dvm.h"
#include "dvm_ffi.h"
#include "dvm_external_ffi.h"
#include <SDL.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

static IsoPoint points[]={
    {-64,0,-64},{64,0,-64},{64,0,64},{-64,0,64},
    {-64,128,-64},{64,128,-64},{64,128,64},{-64,128,64}
};
#define QUAD(a,b,c,d,color) {a,b,c,color},{a,c,d,color}
static IsoFace faces[]={
    QUAD(4,5,6,7,0xffff), QUAD(0,1,5,4,0xffff), QUAD(1,2,6,5,0xffff),
    QUAD(2,3,7,6,0xffff), QUAD(3,0,4,7,0xffff), QUAD(0,1,2,3,0xffff)
};
static IsoMesh cube={8,12,points,faces};
static IsoCanvas canvas;
static dvm_ctx *vm;
static int limit,failed,frames,active;
static int px,py,pz;
static int arg(int index){return vm->mem->registers[index].i32;}
static void result(int value){vm->mem->registers[EAX].i32=value;}

static void begin_frame(void){
    int a=arg(EDI),b=arg(ESI),tile=arg(EDX);
    if(active||tile<0){failed=1;result(-1);return;}
    for(int y=0;y<240;y++)for(int x=0;x<320;x++)
        canvas.rgb[y][x]=tile && ((x+y*8/5)/tile+(320-x+y*8/5)/tile)%2?a:b;
    iso_gl_begin(&canvas);
    active=1;
    result(0);
}
static void position(void){
    px=arg(EDI);py=arg(ESI);pz=arg(EDX);
    result(0);
}
static void face_color(void){
    unsigned face=arg(EDI);
    if(face>=6){failed=1;result(-1);return;}
    faces[2*face].color=faces[2*face+1].color=arg(ESI);
    result(0);
}
static void box(void){
    int size=arg(EDI);
    if(!active||size<1||size>1024||px < -8192||px>8192||
       py < -8192||py>8192||pz < -8192||pz>8192){failed=1;result(-1);return;}
    iso_gl_transient(&cube,px,py,pz,size,arg(ESI)&15,0,0);
    result(0);
}
static void rect(void){
    int w=arg(EDI),h=arg(ESI),color=arg(EDX);
    if(!active||w<0||h<0){failed=1;result(-1);return;}
    for(int y=py<0?0:py;y<240&&(long long)y-py<h;y++)
        for(int x=px<0?0:px;x<320&&(long long)x-px<w;x++)
            canvas.rgb[y][x]=color;
    result(0);
}
#ifndef _CAANOO_
static int capture_step;
static SDL_Surface *screen,*pixels;
static void capture(void){
    char path[40];snprintf(path,sizeof path,"frame-%d.ppm",frames);
    FILE *f=fopen(path,"wb");
    if(!f){failed=1;return;}
    fprintf(f,"P6\n320 240\n255\n");
    for(int y=0;y<240;y++)for(int x=0;x<320;x++){
        int c=canvas.rgb[y][x];
        fputc((c>>11)*255/31,f);fputc((c>>5&63)*255/63,f);fputc((c&31)*255/31,f);
    }
    if(ferror(f))failed=1;
    if(fclose(f))failed=1;
}
#endif
static void present(void){
    int stop=0,delay=arg(EDI);
    if(!active||delay<0||delay>1000){failed=1;result(1);return;}
    active=0;
    if(!iso_gl_end(&canvas))failed=1;
#ifndef _CAANOO_
    if(limit){
        if(capture_step>0 && frames%capture_step==0)capture();
        if(frames+1>=limit)stop=1;
    }else if(SDL_BlitSurface(pixels,NULL,screen,NULL)<0 || SDL_Flip(screen)<0)failed=1;
#endif
    frames++;
    if(!limit){
        SDL_Event e;
        while(SDL_PollEvent(&e))if(e.type==SDL_QUIT||e.type==SDL_KEYDOWN||e.type==SDL_JOYBUTTONDOWN)stop=1;
        SDL_Delay(delay);
    }
    result(stop||failed);
}
#ifdef STUDIO_SHARED
int primitive_main(int argc,char **argv){
#else
int main(int argc,char **argv){
#endif
    char *slash=strrchr(argv[0],'/');
    if(slash){*slash=0;if(chdir(argv[0]))return 1;}
#ifndef _CAANOO_
    if(argc==3 && !strcmp(argv[1],"--frames")){
        if(getenv("DUMLET_CAPTURE"))capture_step=atoi(getenv("DUMLET_CAPTURE"));
        limit=atoi(argv[2]);if(limit<=0||limit>10000)return 1;
    }
#endif
    if(!limit){
        if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_JOYSTICK))return 2;
        atexit(SDL_Quit);
        if(SDL_NumJoysticks())SDL_JoystickOpen(0);
#ifndef _CAANOO_
        screen=SDL_SetVideoMode(320,240,16,SDL_SWSURFACE);
        pixels=SDL_CreateRGBSurfaceFrom(canvas.rgb,320,240,16,640,0xf800,0x07e0,0x001f,0);
        if(!screen||!pixels)return 3;
#endif
    }
    if(!iso_gl_open())return 4;
    vm=dvm_vm_create(0,0);if(!vm)return 5;
    init_internal_ffi(vm);init_external_ffi((reg_u*)vm->mem->registers,vm->mem->mem_space);
    iso_gl_mesh_path(ISO_MESH_MERGED);
#define BIND(id,name,fn) do{dvm_ext_func_map[id]=name;ffi_converter_ptrs[id]=fn;}while(0)
    BIND(55,"beginFrame",begin_frame);
    BIND(56,"position",position);
    BIND(57,"boxFace",face_color);
    BIND(58,"drawBox",box);
    BIND(59,"drawRect",rect);
    BIND(60,"present",present);
#undef BIND
    if(dvm_interpret(vm,"game.vm"))return 6;
    dvm_run(vm);dvm_vm_destroy(vm);
    iso_gl_close();
    return failed || !frames || active || (limit && frames!=limit);
}
