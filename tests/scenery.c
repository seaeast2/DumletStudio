// Studio renderer benchmark for the PlatLand DUV1 scene. Link --debug exits automatically.
#include "scenery.h"
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <GLES/gl.h>
#include <SDL/SDL.h>
static IsoCanvas canvas;
static SDL_Surface *video,*src;
static int display(void){return SDL_BlitSurface(src,NULL,video,NULL)==0&&SDL_Flip(video)==0;}
static unsigned micros(void){
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
    return (unsigned)t.tv_sec*1000000u+t.tv_nsec/1000;
}
#define CHECK(ok) do{if(!(ok)){fprintf(stderr,"scenery failed line %d\n",__LINE__);exit(1);}}while(0)
static uint16_t reference[3][240][320];
static unsigned char rgba[240][320][4];
static void sample(int mode,int f,int k){
#ifdef _CAANOO_
    if(mode){
        glReadPixels(0,0,320,240,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
        CHECK(!glGetError());
        for(int j=0;j<240;j++)for(int i=0;i<320;i++){
            uint8_t *p=rgba[239-j][i];
            canvas.rgb[j][i]=((p[0]>>3)<<11)|((p[1]>>2)<<5)|(p[2]>>3);
        }
    }
#endif
    int changed=0,black=0,err=0;
    for(int y=0;y<240;y++)for(int x=0;x<320;x++){
        int c=canvas.rgb[y][x],b=reference[k][y][x];
        if(mode==1)reference[k][y][x]=c;
        else{
            changed+=b!=c;
            err+=8*abs((c>>11)-(b>>11))+4*abs(((c>>5)&63)-((b>>5)&63))+8*abs((c&31)-(b&31));
        }
        black+=!c;
    }
    printf("image mode=%d frame=%d changed=%d black=%d mae=%.3f\n",mode,f,changed,black,err/230400.);
    CHECK(black<2000&&(mode!=2||!changed)&&err<230400*14);
#ifndef _CAANOO_
    char file[64];snprintf(file,sizeof file,"scene-%d-%d.bin",mode,f);
    FILE *o=fopen(file,"wb");CHECK(o&&fwrite(canvas.rgb,1,sizeof canvas.rgb,o)==sizeof canvas.rgb);fclose(o);
#endif
}
static unsigned peak(void){
    FILE *f=fopen("/proc/self/status","r");
    char line[160]; unsigned high=0,now=0;
    if(!f)return 0;
    while(fgets(line,sizeof line,f)){
        sscanf(line,"VmHWM: %u",&high);
        sscanf(line,"VmRSS: %u",&now);
    }
    fclose(f);return high?high:now;
}
static int order(const void *a,const void *b){return *(const int*)a-*(const int*)b;}
static void trial(Renderer *r,Scenery *s,int mode,int rep){
    unsigned start=0,dt[120],output=0;
    CHECK(scenery_prepare(r,s,mode==2?STATIC_REQUIRE_VBO:STATIC_ARRAY));
    StaticCost initial=scenery_cost(s);
    CHECK(initial.vbos==(mode==2?2:0));
    int capture=rep<0;
    for(int f=capture?0:-8;f<120;f++){
        if(capture&&f!=0&&f!=60&&f!=119)continue;
        if(!f){if(mode)glFinish();start=micros();}
        unsigned t=micros();
        StaticCamera cam;
        scenery_camera(s,&cam,0,0,0,f<0?1:f+1);
        FrameDesc fd={mode?RENDER_RESIDENT:RENDER_CPU,0,ISO_MESH_STANDARD,capture&&!mode};
#ifndef _CAANOO_
        fd.capture_only=1;
#endif
        CHECK(renderer_begin(r,fd)&&renderer_begin_models(r));
        if(!mode)memset(canvas.rgb,0,sizeof canvas.rgb);
        CHECK(renderer_draw_scenery(r,s,&cam));
#ifdef _CAANOO_
        if(capture)sample(mode,f,f==0?0:f==60?1:2);
#endif
        unsigned submit=micros();
        CHECK(renderer_end(r));
#ifdef _CAANOO_
        if(!fd.capture_only)CHECK(renderer_present(r,mode?NULL:display));
#else
        if(capture)sample(mode,f,f==0?0:f==60?1:2);
        if(renderer_pending(r))CHECK(renderer_present(r,display));
#endif
        if(f>=0){unsigned end=micros();dt[f]=end-t;output+=end-submit;}
    }
    if(mode)glFinish();
    unsigned elapsed=micros()-start;
    StaticCost done=scenery_cost(s);
    CHECK(done.vertex_bytes==initial.vertex_bytes&&done.texture_bytes==initial.texture_bytes);
    if(!capture){
        CHECK(done.draws==256);
        qsort(dt,120,sizeof(unsigned),order);
        printf("run=%d mode=%d us=%u output=%u p95=%u p99=%u draws=%u geometry=%u textures=%u rssKiB=%u fps=%.3f\n",
            rep,mode,elapsed,output,dt[113],dt[118],done.draws/128,done.vertex_bytes,done.texture_bytes,peak(),120000000./elapsed);
    }
    scenery_release(s);
}
int main(int argc,char **argv){
    if(argc==2){Scenery *candidate=scenery_read(argv[1]);if(!candidate)return 2;scenery_free(candidate);return 0;}
    setbuf(stdout,NULL);
    Scenery *s=scenery_read("scenery.bin");CHECK(s);
    Renderer *r=renderer_open(&canvas,1,1);CHECK(r);
#ifdef STATIC_FAULT_TEST
    setenv("FAIL_VBO","1",1);
    CHECK(!scenery_prepare(r,s,STATIC_REQUIRE_VBO));
    CHECK(scenery_prepare(r,s,STATIC_PREFER_VBO)&&!scenery_cost(s).vbos);
    scenery_release(s);unsetenv("FAIL_VBO");
#endif
    trial(r,s,1,-1);trial(r,s,2,-1);
#ifdef _CAANOO_
    for(int i=0;i<5;i++){trial(r,s,1+i%2,i);trial(r,s,2-i%2,i);}
#endif
    renderer_close(r);
    r=renderer_open(&canvas,0,0);CHECK(r);
    CHECK(SDL_Init(SDL_INIT_VIDEO)==0);
    video=SDL_SetVideoMode(320,240,16,SDL_SWSURFACE);
    src=SDL_CreateRGBSurfaceFrom(canvas.rgb,320,240,16,640,0xf800,0x7e0,31,0);
    CHECK(video&&src);SDL_ShowCursor(SDL_DISABLE);
    trial(r,s,0,-1);
#ifdef _CAANOO_
    for(int i=0;i<5;i++)trial(r,s,0,i);
#endif
    scenery_free(s);renderer_close(r);SDL_FreeSurface(src);SDL_Quit();return 0;
}
