// Studio scene player. Projects supply bytecode, art and a versioned resource index.
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <stdint.h>
#include <unistd.h>
#include <string.h>
#include <sys/resource.h>
#include <SDL.h>
#include "../rumble.h"
#include "dvm.h"
#include "dvm_ffi.h"
#include "dvm_string.h"
#include "dvm_external_ffi.h"
#include "gles.h"
#include "render_metrics.h"
#ifdef STUDIO_METRICS
RenderMetrics renderMetrics;
#endif
#include "levels.h"
#include "rig.h"

static dvm_ctx *vm;
static int failed;
static int fault(const char *message){
    if(!failed)fprintf(stderr,"Studio: %s\n",message);
    failed=1;return -1;
}
static int clamp(int a,int l,int h){return a<l?l:a>h?h:a;}
static int sq(int a){return a*a;}
static const int sx[]={0,5,9,12,13,12,9,5,0,-5,-9,-12,-13,-12,-9,-5};
static int direction(int dx,int dz){
    int dir=0,score=INT_MIN;
    for(int i=0;i<16;i++){
        int n=sx[i]*dx+sx[(i+4)&15]*dz;
        if(n>score){score=n;dir=i;}
    }
    return dir;
}
static uint32_t checksum(const void *buf,size_t length){
    const uint8_t *b=buf;
    uint32_t h=2166136261u;
    while(length--)h=(h^(*b++))*16777619u;
    return h;
}
#ifndef _CAANOO_
static int editorPreview;
static unsigned previewGroup;
#else
#define editorPreview 0
#endif
static int soundOn,gpu,previewID,testing,smoke,compare;
static int heroX,heroZ,camX,camZ,siteX,siteZ;
static int dist(int x,int z){return sq(x-heroX)+sq(z-heroZ);}
static Level *level;
static Marker *startPoint;
static unsigned opened;
static struct {int x,z,enabled;} mob[8];
typedef struct {int x,z,dx,dz,ttl; unsigned tag; uint16_t rim,core;} Missile;
static unsigned impactTags;
static Missile shot[48];
enum { MARGIN=24, WIDTH=2560, LENGTH=1536 };
#define EACH_MARKER(i) for(int i=0;level && i<level->info.count;i++)
static void scatter(int,int,int,int,int);
static void triggerEffect(int,int);
enum { HIT_SPARK,ICE,FEATHER,EMBER,SALT,DUST,HEART,SPLASH,BLADE_FX,BOLT_FX,ARROW_FX,FX_COUNT };
/* Optional game-specific native module (e.g. wick-tide/native). Default build is pure generic. */
#ifdef STUDIO_GAME_MODULE
#include "contacts.inc"
#include "actors.inc"
#else
#include "generic.inc"
#endif
#include "clock.inc"
static SDL_Joystick *pad;
enum {LEFT=1,RIGHT=2,UP=4,DOWN=8,FIRE=16,ROLL=32,BURST=64,HEAL=128,MENU=256,BAG=512,CHART=1024,SWAP=2048};
#include "input.inc"
static int frames,elapsed;
static IsoPoint project(int,int,int);
static int instanceOp(int,int,int,int,int,int);
static int layoutValue(int,int);
static int projectSetting(int);
static uint32_t noise(unsigned);
static int sampleFrame(int,int);
static int requestRenderer(int);
static int wantsFrame(int);
static void sound(int);
static void resetView(void);
static void simulateFx(void);
static int frameInput(void);
static int beginView(int,int,int,int,int,int);
static int endView(void);
static int drawCommand(int,int,int,int,int,int);
static int modelCommand(int,int,int,int,int,int);
static int uiString(int,int,int,int,int,int);
static int worldCommand(int,int,int,int,int,int);
static int configuration(int,int,int);
static int poseCommand(int,int,int,int,int,int);
static int replayProbe(int,int,int,int,int,int);
#include "storage.inc"
#include "scene.inc"
// The script ABI uses the six integer argument registers, without a GDScript bridge.
#define ARG(reg) vm->mem->registers[reg].i32
#define API(index,name,impl) static void call_##name(void){ \
    int a=ARG(EDI),b=ARG(ESI),c=ARG(EDX),d=ARG(ECX),e=ARG(R08),f=ARG(R09); \
    ARG(EAX)=(impl); }
#include "api.inc"
#undef API
static const char *tr(const char*);
static int runScript(void){
    // Select the heap ABI emitted by dumletc for this game's main VM.
    FILE *program=fopen("game.vm","rb");
    if(!program)return fault("missing game.vm");
    static const char marker[]="!arc_v2\n";
    char prefix[sizeof marker-1];
    int arc=fread(prefix,1,sizeof prefix,program)==sizeof prefix &&
            memcmp(prefix,marker,sizeof prefix)==0;
    fclose(program);
    vm=dvm_vm_create(arc,0);
    if(!vm)return 7;
    init_internal_ffi(vm);init_external_ffi((reg_u*)vm->mem->registers,vm->mem->mem_space);
    ffi_ptrs[63]=(ffi_ptr)tr;
#define API(index,name,impl) dvm_ext_func_map[index]=#name;ffi_converter_ptrs[index]=call_##name;
#include "api.inc"
#undef API
    int rc=dvm_interpret(vm,"game.vm");
    if(!rc)dvm_run(vm);
    dvm_vm_destroy(vm);
    return rc||failed;
}
#include "view.inc"
#include "platform.inc"
