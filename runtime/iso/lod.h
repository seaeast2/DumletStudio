#ifndef STUDIO_LOD_H
#define STUDIO_LOD_H
#include "iso.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>

enum { LOD_MODELS=ISO_MODEL_LIMIT, LOD_BUDGET=128*1024 };
typedef struct {
    IsoMesh mesh;
    long offset;
    unsigned limit,last;
} LodEntry;
typedef struct {
    FILE *file;
    LodEntry entry[LOD_MODELS][2];
    unsigned frame,bytes,peak,loads,evicted,misses,budget;
} LodBank;
static uint32_t lodHash(uint32_t h,const void *ptr,size_t n){
    const uint8_t *p=ptr;
    while(n--)h=(h^*p++)*16777619u;
    return h;
}
static void lodDrop(LodBank *b,LodEntry *e){
    if(!e->mesh.f)return;
    b->bytes-=9*e->mesh.nf;free(e->mesh.f);e->mesh.f=NULL;b->evicted++;
}
static void lodClose(LodBank *b){
    for(int i=0;i<LOD_MODELS;i++)for(int j=0;j<2;j++)lodDrop(b,&b->entry[i][j]);
    if(b->file)fclose(b->file);
    memset(b,0,sizeof *b);
}
static int lodDecode(LodBank *b,const IsoMesh *models,unsigned count,uint32_t bankHash){
    uint16_t header[6];uint32_t source,expected;
    FILE *f=b->file;
    if(fread(header,12,1,f)!=1||memcmp(header,"DLO1",4)||header[4]!=count||
       count>LOD_MODELS||header[5]>count*2)return 0;
    memcpy(&source,header+2,4);
    if(source!=bankHash)return 0;
    uint32_t h=lodHash(2166136261u,header,12);
    for(int i=0;i<header[5];i++){
        struct {uint8_t id,tier,limit,reserved;uint16_t nv,nf;} rec;
        if(fread(&rec,8,1,f)!=1||rec.id>=count||!rec.tier||rec.tier>2||rec.reserved||
           !rec.limit||rec.limit>96||rec.nv!=models[rec.id].nv||!rec.nf||rec.nf>=models[rec.id].nf)return 0;
        h=lodHash(h,&rec,8);
        LodEntry *e=&b->entry[rec.id][rec.tier-1];
        if(e->limit)return 0;
        e->mesh=(IsoMesh){rec.nv,rec.nf,models[rec.id].v,NULL};
        e->offset=ftell(f);e->limit=rec.limit;
        for(int j=0;j<rec.nf;j++){
            IsoFace t;
            if(fread(&t,8,1,f)!=1||t.a>=rec.nv||t.b>=rec.nv||t.c>=rec.nv||
               t.a==t.b||t.a==t.c||t.b==t.c)return 0;
            h=lodHash(h,&t,8);
        }
        for(int j=0;j<rec.nf;j++){
            int k=fgetc(f);if((unsigned)k>=27)return 0;
            h=(h^k)*16777619u;
        }
    }
    return fread(&expected,4,1,f)==1&&h==expected&&fgetc(f)==EOF&&!ferror(f);
}
// Missing optional banks are valid. A malformed mapping never reaches a draw.
static int lodOpen(LodBank *b,const char *path,const IsoMesh *models,unsigned count){
    lodClose(b);b->budget=LOD_BUDGET;
    b->file=fopen(path,"rb");
    if(!b->file)return errno==ENOENT;
    uint32_t hash=2166136261u;
    for(unsigned i=0;i<count;i++){
        uint16_t pair[]={models[i].nv,models[i].nf};
        hash=lodHash(hash,pair,4);
        hash=lodHash(hash,models[i].v,6*models[i].nv);
        hash=lodHash(hash,models[i].f,8*models[i].nf);
    }
    if(lodDecode(b,models,count,hash))return 1;
    lodClose(b);return 0;
}
static void lodFrame(LodBank *b){
    b->frame++;
}
// Hold previously visible meshes across camera cuts. Reclaim the least
// recently drawn mesh only under pressure. Never evict a live frame.
static int lodReserve(LodBank *b,unsigned bytes){
    while(b->bytes+bytes>b->budget){
        LodEntry *victim=NULL;
        unsigned oldest=0;
        for(int i=0;i<LOD_MODELS;i++)for(int j=0;j<2;j++){
            LodEntry *e=&b->entry[i][j];
            unsigned age=b->frame-e->last;
            if(e->mesh.f && age>oldest){victim=e;oldest=age;}
        }
        if(!victim)return 0;
        lodDrop(b,victim);
    }
    return 1;
}
static int lodFetch(LodBank *b,LodEntry *e){
    unsigned bytes=e->mesh.nf*9;
    if(!e->mesh.f){
        if(!bytes||bytes>b->budget)return 0;
        if(!lodReserve(b,bytes)){b->misses++;return 0;}
        IsoFace *f=malloc(bytes);
        if(!f||fseek(b->file,e->offset,SEEK_SET)||fread(f,bytes,1,b->file)!=1){
            free(f);b->misses++;return 0;
        }
        e->mesh.f=f;b->loads++;b->bytes+=bytes;
        if(b->bytes>b->peak)b->peak=b->bytes;
    }
    e->last=b->frame;
    return 1;
}
// 0 auto, 1 original, 2 medium, 3 far. Ceiling is the coarsest allowed tier.
static int lodPick(const LodEntry *e,int pixels,int prev,int mode,int ceiling,int lite){
    for(int t=ceiling;t>0;t--){
        int edge=t==2?(lite?32:28):(lite?72:56);
        if(prev>=t)edge+=4;
        if(edge>(int)e[t-1].limit)edge=e[t-1].limit;
        if(!mode&&prev<t&&edge==(int)e[t-1].limit)edge-=2;
        if(!e[t-1].limit||pixels>(int)e[t-1].limit)continue;
        if(mode?t<mode:pixels<=edge)return t;
    }
    return 0;
}
#endif
