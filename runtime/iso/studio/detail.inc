// Original vertices and normalized skin weights stay owned by the bank.
// Only the derived face array and its quantized light normals are streamed.
#include "lod.h"
static LodBank lod;
static int lodOff;
static uint8_t decorTier[15][SLOTS+1],markerTier[32],enemyTier[8];
static unsigned detailDraws[3],sourceTriangles,distantBase,distantDrawn;
static void detailReset(void){
    memset(decorTier,0,sizeof decorTier);
    memset(markerTier,0,sizeof markerTier);memset(enemyTier,0,sizeof enemyTier);
}
static void detailFrame(void){
    lodFrame(&lod);
    memset(detailDraws,0,sizeof detailDraws);
    sourceTriangles=distantBase=distantDrawn=0;
}
static const IsoMesh *detailModel(int id,int y,int z,int size,uint8_t *state,const Marker *m,int ceiling){
    const IsoMesh *base=shape(id);
    detailNormals=NULL;
    sourceTriangles+=base->nf;
    if(id>=MODEL_COUNT||!state)return base;
    int depth=1600-4*(z-camZ)-3*(y+size/2);
    int pixels=(1600*size+clamp(depth,200,3200)-1)/clamp(depth,200,3200);
    int mode=0;
    if(m&&(m->kind==LV_PROP||m->kind==LV_NPC)){
        mode=m->d&3;
        int maxTier=2-((m->d>>2)&3);
        if(maxTier<ceiling)ceiling=maxTier;
    }
    LodEntry *e=lod.entry[id];
    int t=lodOff?0:lodPick(e,pixels,*state,mode,ceiling,lightMode);
    while(t&&!lodFetch(&lod,e+t-1))t=lodPick(e,pixels,*state,mode,t-1,lightMode);
    *state=t;
    detailDraws[t]++;
    const IsoMesh *result=t?&e[t-1].mesh:base;
    if(t)detailNormals=(const uint8_t *)(result->f+result->nf);
    if(pixels<=28){distantBase+=base->nf;distantDrawn+=result->nf;}
    return result;
}
static void detailClose(void){lodClose(&lod);}
static int detailOpen(void){
    lodOff=getenv("STUDIO_LOD_OFF")!=NULL;
#ifdef _CAANOO_
    const char *path="lod.bin";
#else
    const char *path="lod.bin";
#endif
    if(!lodOpen(&lod,path,model,modelCount))return 0;
    atexit(detailClose);
    return 1;
}
