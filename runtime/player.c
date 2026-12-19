#include "render.h"
#include "dvm.h"
#include "dvm_ffi.h"
#include "dvm_external_ffi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifndef OFFLINE
#include <SDL.h>
static SDL_Surface *screen,*canvas;
static SDL_Joystick *pad;
static Uint32 previous;
#endif

static dvm_ctx *vm;
static int frames, limit, failed;
static const char *output;
static int trace;
#ifdef OFFLINE
static int bridge;
static int read_node(int *values){
    int key;
    if(scanf("%d%d%d%d",&key,values,values+1,values+2)!=4) exit(1);
    return key;
}
#endif

static int values[3]={0,0,33333};
static void node_value(void){
    dvm_reg_u *r=vm->mem->registers;
    unsigned index=r[EDI].i32;
    r[EAX].i32=index<3?values[index]:0;
}

static void pose(void){
    dvm_reg_u *r=vm->mem->registers;
    int group=r[EDI].i32;
    if(group>=3 && group<GROUPS)
        offsets[group]=(Offset){r[ESI].i32,r[EDX].i32};
}

static int dump(void){
    FILE *f=fopen(output,"wb");
    if(!f) return 1;
    fprintf(f,"P6\n320 240\n255\n");
    for(int y=0;y<HEIGHT;y++) for(int x=0;x<WIDTH;x++){
        int v=pixels[y][x];
        fputc((v>>11)*255/31,f);
        fputc(((v>>5)&63)*255/63,f);
        fputc((v&31)*255/31,f);
    }
    return fclose(f)!=0;
}

static int present(int a,int b,int c){
#ifdef OFFLINE
    // The Godot host receives one newline-terminated list of group offsets per tick.
    if(bridge){
        int input;
        frames++;
        if(bridge==2){
            // stdin is a full-duplex packet socket. Leave stdout for script logs.
            char packet[1024];
            int n=snprintf(packet,sizeof packet,"%d %d ",a,b);
            for(int i=3;i<GROUPS;i++){
                n+=snprintf(packet+n,sizeof packet-n,"%d %d ",offsets[i].x,offsets[i].y);
                if(n >= (int)sizeof packet) exit(1);
            }
            if(write(STDIN_FILENO,packet,n)!=n) exit(1);
            return read_node(values);
        }
        for(int i=3;i<GROUPS;i++) printf("%d %d ",offsets[i].x,offsets[i].y);
        puts("");
        fflush(stdout);
        return scanf("%d",&input)==1 ? input : -1;
    }
#endif
    if(trace){printf("%d %d %d\n",a,b,c);return ++frames==limit?-1:0;}
    draw_frame(a,b,c);
    frames++;
    if(limit){
        if(frames==limit){failed=dump();return -1;}
        return 0;
    }
#ifndef OFFLINE
    if(SDL_BlitSurface(canvas,NULL,screen,NULL)<0 || SDL_Flip(screen)<0){
        fprintf(stderr,"%s\n",SDL_GetError());failed=1;return -1;
    }
    SDL_Event e;
    while(SDL_PollEvent(&e)){
        if(e.type==SDL_QUIT || e.type==SDL_JOYBUTTONDOWN ||
          (e.type==SDL_KEYDOWN && e.key.keysym.sym==SDLK_ESCAPE)) return -1;
    }
    Uint32 elapsed=SDL_GetTicks()-previous;
    if(elapsed<33) SDL_Delay(33-elapsed);
    previous=SDL_GetTicks();
    Uint8 *keys=SDL_GetKeyState(NULL);
    int x=pad && SDL_JoystickNumAxes(pad)>0?SDL_JoystickGetAxis(pad,0):0;
    if(keys[SDLK_LEFT] || x< -8000) return 1;
    if(keys[SDLK_RIGHT] || x>8000) return 2;
#endif
    return 0;
}

// Registered by name before DVM resolves external calls. Slot 55 is unused upstream.
static void frame(void){
    dvm_reg_u *r=vm->mem->registers;
    r[EAX].i32=present(r[EDI].i32,r[ESI].i32,r[EDX].i32);
}
int main(int argc,char **argv){
    char *bytecode="game.vm";
#ifdef OFFLINE
    if(argc==3 && !strcmp(argv[1],"--node")){
        bridge=2;
        bytecode=argv[2];
        argc=1;
        read_node(values);
    } else if(argc==2 && !strcmp(argv[1],"--pipe")) bridge=1;
    else
#endif
    if(argc!=1 && argc!=3){fprintf(stderr,"Usage: player [frame-number output.ppm|--track]\n");return 2;}
    if(argc==3){
        limit=atoi(argv[1]);output=argv[2];
        trace=strcmp(output,"--track")==0;
        if(limit<1 || limit>3600) return 2;
    }
#ifdef OFFLINE
    if(!limit && !bridge) return 2;
#else
    if(!limit){
        if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_JOYSTICK)<0) goto error;
        atexit(SDL_Quit);
        screen=SDL_SetVideoMode(WIDTH,HEIGHT,16,SDL_SWSURFACE);
        canvas=SDL_CreateRGBSurfaceFrom(pixels,WIDTH,HEIGHT,16,WIDTH*2,0xf800,0x07e0,0x001f,0);
        if(!screen || !canvas) goto error;
        SDL_WM_SetCaption("Cloudpost | Left / Right | Esc",NULL);
        if(SDL_NumJoysticks()>0) pad=SDL_JoystickOpen(0);
    }
#endif
    char *slash=strrchr(argv[0],'/');
    if(slash){*slash=0;if(chdir(argv[0])){perror("sample folder");return 1;}}
#ifdef OFFLINE
    if(!bridge)
#endif
    if(!load_level("scene.level")){fprintf(stderr,"Invalid scene.level\n");return 1;}
    vm=dvm_vm_create(0,0);
    if(!vm) return 1;
    init_internal_ffi(vm);
    init_external_ffi((reg_u*)vm->mem->registers,vm->mem->mem_space);
    dvm_ext_func_map[55]="frame";
    ffi_converter_ptrs[55]=frame;
    dvm_ext_func_map[56]="pose";
    ffi_converter_ptrs[56]=pose;
    dvm_ext_func_map[57]="node_value";
    ffi_converter_ptrs[57]=node_value;
    if(dvm_interpret(vm,bytecode)!=0) failed=1;
    else dvm_run(vm);
    dvm_vm_destroy(vm);
#ifndef OFFLINE
    if(canvas) SDL_FreeSurface(canvas);
    if(pad) SDL_JoystickClose(pad);
#endif
    return failed || !frames || (limit && frames!=limit);
#ifndef OFFLINE
error:
    fprintf(stderr,"%s\n",SDL_GetError());
    return 1;
#endif
}
