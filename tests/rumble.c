// Compile against the Caanoo SDK's SDL headers, with no device or SDL linkage.
#include <assert.h>
#include <stdint.h>
#include <string.h>
#define _CAANOO_
#include "../runtime/iso/rumble.h"
static Uint32 now;
static int strength,closed,opens,fail;
Uint32 SDL_GetTicks(void){return now;}
static int duration,enabled;
static int start(void){opens++;return fail?-1:0;}
static int enable(int on){enabled=on;return 0;}
static int play(int ms,int value){assert(enabled && value==126);strength=value;duration=ms;return 0;}
static int stop(void){strength=0;return 0;}
static int finish(void){assert(!strength);closed++;enabled=0;return 0;}
void *dlopen(const char *name,int flags){assert(flags&RTLD_LAZY);return &opens;}
int dlclose(void *lib){assert(lib==&opens);return 0;}
void *dlsym(void *lib,const char *name){
    if(!strcmp(name,"DGE_HapticOpen"))return start;
    if(!strcmp(name,"DGE_HapticEnable"))return enable;
    if(!strcmp(name,"DGE_HapticPlay"))return play;
    if(!strcmp(name,"DGE_HapticStop"))return stop;
    if(!strcmp(name,"DGE_HapticClose"))return finish;
    return NULL;
}
int main(void){
    now=UINT32_MAX-55;
    assert(iso_rumble(110)&&strength&&duration==110);
    now+=109;
    iso_rumble_poll(0);
    assert(strength&&!iso_rumble(180));
    now++;
    iso_rumble_poll(0);
    assert(!strength);
    assert(iso_rumble(999)&&duration==180);
    now+=180;
    iso_rumble_poll(0);
    assert(!strength);
    assert(iso_rumble(100));
    iso_rumble_poll(1);
    assert(!strength&&opens==1);
    assert(iso_rumble(100));
    iso_rumble_close();
    assert(closed==1&&!strength);
    fail=1;
    assert(!iso_rumble(100)&&!iso_rumble(100)&&opens==2);
    iso_rumble_close();
    assert(closed==1);
}
