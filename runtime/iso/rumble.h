#ifndef ISO_RUMBLE_H
#define ISO_RUMBLE_H

// Single SDL event loop. Use the firmware DGE motor interface without
// requiring its graphics dependencies on the CPU renderer or in QEMU.
#ifdef _CAANOO_
#include <SDL.h>
#include <dlfcn.h>
static struct {
    void *lib;
    int (*open)(void),(*enable)(int),(*play)(int,int),(*stop)(void),(*close)(void);
    int ready,active;
    Uint32 deadline;
} isoMotor;

static int iso_rumble_open(void){
    if(isoMotor.ready)return isoMotor.ready>0;
    isoMotor.ready=-1;
    void *lib=dlopen("libdge20.so",RTLD_LAZY|RTLD_LOCAL);
    if(!lib)return 0;
    isoMotor.open=dlsym(lib,"DGE_HapticOpen");
    isoMotor.enable=dlsym(lib,"DGE_HapticEnable");
    isoMotor.play=dlsym(lib,"DGE_HapticPlay");
    isoMotor.stop=dlsym(lib,"DGE_HapticStop");
    isoMotor.close=dlsym(lib,"DGE_HapticClose");
    if(!isoMotor.open||!isoMotor.enable||!isoMotor.play||!isoMotor.stop||
       !isoMotor.close||isoMotor.open()<0){
        dlclose(lib);
        return 0;
    }
    if(isoMotor.enable(1)<0){
        isoMotor.close();
        dlclose(lib);
        return 0;
    }
    isoMotor.lib=lib;
    isoMotor.ready=1;
    return 1;
}
static int iso_rumble(int ms){
    if(ms<=0){
        if(isoMotor.active)isoMotor.stop();
        isoMotor.active=0;
        return 0;
    }
    if(isoMotor.active||!iso_rumble_open())return 0;
    if(ms>180)ms=180;
    if(isoMotor.play(ms,126)<0)return 0;
    isoMotor.deadline=SDL_GetTicks()+ms;
    isoMotor.active=1;
    return 1;
}
static void iso_rumble_poll(int stop){
    // On Caanoo the busy flag can outlast the requested pattern. Stop explicitly.
    if(isoMotor.active && (stop || (Sint32)(SDL_GetTicks()-isoMotor.deadline)>=0))iso_rumble(0);
}
static void iso_rumble_close(void){
    iso_rumble(0);
    if(isoMotor.ready>0){
        isoMotor.close();
        dlclose(isoMotor.lib);
        isoMotor.lib=NULL;
    }
    isoMotor.ready=0;
}
#else
static int iso_rumble(int ms){(void)ms;return 0;}
static void iso_rumble_poll(int stop){(void)stop;}
static void iso_rumble_close(void){}
#endif
#endif
