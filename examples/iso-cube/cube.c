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
    QUAD(4,5,6,7,0xff12), QUAD(0,1,5,4,0x32fe), QUAD(1,2,6,5,0xfa4a),
    QUAD(2,3,7,6,0x1e79), QUAD(3,0,4,7,0x996e), QUAD(0,1,2,3,0x1268)
};
static IsoMesh cube={8,12,points,faces};
static IsoCanvas canvas;
static dvm_ctx *vm;
static int test,failed,frames;
#ifndef _CAANOO_
static SDL_Surface *screen,*pixels;
static void verify(int n){
    char path[40];snprintf(path,sizeof path,"cube-%d.ppm",n);
    FILE *f=fopen(path,"wb");
    if(!f){failed=1;return;}
    int colored=0;
    for(int y=0;y<240;y++)for(int x=0;x<320;x++)
        if(canvas.rgb[y][x]!=0x10c4 && canvas.rgb[y][x]!=0x1967)colored++;
    if(colored<5000 || colored>30000 || (canvas.rgb[89][160]&0xf800)!=0xf800)failed=1;
    fprintf(f,"P6\n320 240\n255\n");
    for(int y=0;y<240;y++)for(int x=0;x<320;x++){
        int c=canvas.rgb[y][x];
        fputc((c>>11)*255/31,f);fputc((c>>5&63)*255/63,f);fputc((c&31)*255/31,f);
    }
    fclose(f);
    printf("frame %d: %d geometry pixels\n",n,colored);
}
#endif
static void spin(void){
    dvm_reg_u *r=vm->mem->registers;
    int a=r[EDI].i32, t=r[ESI].i32,stop=0;
    for(int y=0;y<240;y++)for(int x=0;x<320;x++)
        canvas.rgb[y][x]=((x+y*8/5)/35+(320-x+y*8/5)/35)%2?0x10c4:0x1967;
    iso_gl_begin(&canvas);
    /* Draw foreground first so the second cube exercises the depth buffer. */
    iso_gl_mesh(&cube,160,0,258,94,a,0,0);
    iso_gl_mesh(&cube,209,0,158,60,-a,0,0);
    for(int i=0;i<16;i++)for(int x=0;x<12;x++)for(int y=0;y<3;y++)
        canvas.rgb[y+219][x+34+i*16]=a==i?0xff12:0x438a;
    if(!iso_gl_end(&canvas))failed=1;
    frames++;
#ifndef _CAANOO_
    if(test){
        if(t==0 || t==6)verify(t);
        if(t==47)stop=1;
    }else if(SDL_BlitSurface(pixels,NULL,screen,NULL)<0 || SDL_Flip(screen)<0)failed=1;
#endif
    if(!test){
        SDL_Event e;
        while(SDL_PollEvent(&e))if(e.type==SDL_QUIT||e.type==SDL_KEYDOWN||e.type==SDL_JOYBUTTONDOWN)stop=1;
        SDL_Delay(45);
    }
    r[EAX].i32=stop||failed;
}
int main(int argc,char **argv){
    char *slash=strrchr(argv[0],'/');
    if(slash){*slash=0;if(chdir(argv[0]))return 1;}
#ifndef _CAANOO_
    test=argc>1 && !strcmp(argv[1],"--test");
#endif
    if(!test){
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
    dvm_ext_func_map[55]="spin";ffi_converter_ptrs[55]=spin;
    if(dvm_interpret(vm,"game.vm"))return 6;
    dvm_run(vm);dvm_vm_destroy(vm);
    iso_gl_close();
    return failed || !frames || (test && frames!=48);
}
