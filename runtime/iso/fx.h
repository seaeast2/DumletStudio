#ifndef STUDIO_FX_H
#define STUDIO_FX_H
#include "iso.h"
enum { FX_CAP=128, FX_LITE=48, FX_STEPS=8, FX_SOURCES=32 };
enum { FX_POINT, FX_RING, FX_CONE };
typedef struct { uint8_t size,r,g,b,a; } FxKey;
// DLV2 emitter payload. Speeds in sixteenths of a world unit per tick.
typedef struct {
    uint8_t shape,local,rate,burst,life,slow,fast;
    int8_t gravity;
    uint8_t add,priority,trail,seed;
    FxKey key[FX_STEPS];
} FxSpec;
static inline int fx_valid(const FxSpec *s){
    if(s->shape>2||s->local>1||s->rate>80||s->burst>48||!(s->rate|s->burst)||
       !s->life||s->life>100||s->slow>s->fast||s->fast>128||s->gravity< -16||
       s->gravity>16||s->add>1||s->priority>3||s->trail>1)return 0;
    for(int i=0;i<8;i++)if(s->key[i].size>16)return 0;
    return 1;
}
typedef struct {
    const FxSpec *spec;
    int x,y,z,px,py,pz;
    int16_t vx,vy,vz;
    uint8_t age,owner;
} FxParticle;
typedef struct {
    FxSpec spec;
    IsoPoint pos;
    uint32_t rng;
    unsigned phase;
    int started;
} FxSource;
typedef struct {
    FxParticle pool[FX_CAP];
    FxSource source[FX_SOURCES];
    unsigned rng,live,peak,born,died,dropped,replaced,skipped,submitted,visible;
    int limit,reduced;
} FxWorld;
void fx_reset(FxWorld *w,unsigned seed);
void fx_quality(FxWorld *w,int limit,int reduced);
void fx_step(FxWorld *w);
void fx_source(FxWorld *w,int index,IsoPoint pos,int visible);
void fx_emit(FxWorld *w,const FxSpec *s,IsoPoint p,int count);
void fx_line(FxWorld *w,const FxSpec *s,IsoPoint a,IsoPoint b);
void fx_draw(FxWorld *w,IsoCanvas *dst,int cx,int cz,int gpu);
unsigned fx_bytes(void);
#endif
