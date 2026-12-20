#ifndef STUDIO_LEVELS_H
#define STUDIO_LEVELS_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "fx.h"
#include "iso.h"

// DLV2 adds eight collision bytes to each DLV1 record. Both target little-endian PC32 and ARM. Read only the declared records.
enum { LV_START, LV_FLOOR, LV_BOX, LV_ENEMY, LV_BOSS, LV_NPC, LV_TRIGGER, LV_EXIT, LV_PROP, LV_EMITTER, LV_POINT_LIGHT };
typedef struct { int16_t kind,x,z,w,h,a,b,c,d; char text[64];
    uint8_t shape,radius; int8_t base; uint8_t tall,layer,mask,oddX,oddZ,cast,receive; } Marker;
typedef struct { int16_t id,count,quay; char title[40]; } LevelInfo;
typedef struct { uint8_t ambient[3],opacity,receive; int8_t dx,dz; uint8_t gain[27][3]; } Sky;
typedef struct { LevelInfo info; Marker *items; Sky sky; } Level;
static uint8_t faceNormals[49152];
static uint16_t normalOffset[ISO_MODEL_LIMIT],normalCount[ISO_MODEL_LIMIT];
typedef char CheckLevelSizes[(sizeof(LevelInfo)==46 && sizeof(Marker)==92 && sizeof(Sky)==88)?1:-1];
static Level catalog[256];
static Marker records[2048];
static int levelCount;
static uint32_t levelChecksum;
static Level *lookupLevel(int id){
    for(int i=0;i<levelCount;i++)if(catalog[i].info.id==id)return &catalog[i];
    return NULL;
}
static Marker *markerOf(Level *l,int kind,int second){
    if(l)for(int i=0;i<l->info.count;i++){
        Marker *m=l->items+i;
        if(m->kind==kind && !second--)return m;
    }
    return NULL;
}
static int containsPoint(const Marker *m,int x,int z){
    return (unsigned)(x-m->x+m->w)<2u*m->w && (unsigned)(z-m->z+m->h)<2u*m->h;
}
static int validateLevel(Level *l,int models){
    int starts=0,bosses=0,primary=0,optional=0,gates=0,buttons=0,xp=0,waves[4]={0};
    for(int i=0;i<l->info.count;i++){
        Marker *m=l->items+i;
        int a=m->a,b=m->b,c=m->c;
        if(m->text[63] || m->w<0 || m->h<0 || abs(m->x)+m->w>224 || abs(m->z)+m->h>224)return 0;
        if(!m->tall||m->layer>31||m->mask>31||m->oddX>1||m->oddZ>1||m->shape>3||
           (m->shape && m->kind!=LV_TRIGGER)||m->radius>224)return 0;
        if((m->kind==LV_START||m->kind==LV_ENEMY||m->kind==LV_BOSS||m->kind==LV_NPC||m->shape==1) && !m->radius)return 0;
        if(m->kind==LV_FLOOR && (m->w<8||m->h<8))return 0;
        if(m->kind==LV_BOX||m->kind==LV_TRIGGER){
            if(!m->w&&!m->oddX && m->shape!=1 && m->shape!=3)return 0;
            if(!m->h&&!m->oddZ && m->shape!=1 && m->shape!=2)return 0;
        }
        if(m->cast>1||m->receive>1)return 0;
        if(m->kind==LV_POINT_LIGHT||(m->kind==LV_EMITTER && b==1)){
            const uint8_t *p=(const uint8_t*)m->text+52;
            if((unsigned)a>128||p[0]>128||p[5]>64||p[6]>1)return 0;
        }
        switch(m->kind){
        case LV_POINT_LIGHT:break;
        case LV_START:if((unsigned)a>2 || (unsigned)b>4)return 0;starts++;break;
        case LV_EMITTER:{
            FxSpec spec;memcpy(&spec,m->text,sizeof spec);
            if((unsigned)a>128||(unsigned)b>6||(b==1&&!a)||!fx_valid(&spec))return 0;
            break;
        }
        case LV_FLOOR:if((unsigned)a>3)return 0;break;
        case LV_BOX:if((unsigned)a>15)return 0;if(a)gates|=1<<a;if(m->d>0 && a)buttons|=1<<a;break;
        case LV_ENEMY:
            if((unsigned)a>3||b<1||b>3||c<1||(waves[b]+=c)>8||(unsigned)m->d>30000)return 0;
            break;
        case LV_BOSS:
            if(a< -1||a>7||b< -1||b>10||(unsigned)c>30000)return 0;
            bosses++;break;
        case LV_NPC:case LV_PROP:
            if(a<1||a>=models||b<1||b>128||(unsigned)c>15||(unsigned)m->d>11)return 0;
            break;
        case LV_TRIGGER:
            if(b<1)return 0;
            if(a==0 && b<=15)buttons|=1<<b;
            else if(a!=1 || (xp+=b)>100)return 0;
            break;
        case LV_EXIT:
            if((unsigned)b>1||(unsigned)c>1||(b && (!a||c))||a==l->info.id||(a && !lookupLevel(a)))return 0;
            if(b)optional++;else primary++;
            break;
        default:return 0;
        }
    }
    return starts==1 && bosses==1 && primary==1 && optional<=1 && gates==buttons;
}
static int readLevelBytes(FILE *f,void *dst,size_t n,uint32_t *sum){
    if(fread(dst,1,n,f)!=n)return 0;
    for(size_t i=0;i<n;i++)*sum=(*sum^((uint8_t*)dst)[i])*16777619u;
    return 1;
}
static int decodeLevels(FILE *f,int required,int models){
    uint32_t sum=2166136261u,expected;
    uint16_t header[4];
    int used=0;
    if(!readLevelBytes(f,header,8,&sum)||(memcmp(header,"DLV1",4)&&memcmp(header,"DLV2",4)&&memcmp(header,"DLV3",4))||header[2]>256||header[3]>2048)return 0;
    int lit=!memcmp(header,"DLV3",4);
    memset(normalCount,0,sizeof normalCount);
    while(levelCount<header[2]){
        Level *l=&catalog[levelCount];
        LevelInfo *h=&l->info;
        if(!readLevelBytes(f,h,sizeof *h,&sum)||h->id<1||lookupLevel(h->id)||h->title[39]||
           (unsigned)h->quay>1||h->count<3||h->count>32||used+h->count>header[3])return 0;
        if(lit){
            if(!readLevelBytes(f,&l->sky,sizeof(Sky),&sum)||l->sky.opacity>100||l->sky.receive>1)return 0;
        }else{
            memset(&l->sky,128,sizeof(Sky));memset(l->sky.ambient,255,3);
            l->sky.opacity=50;l->sky.receive=1;l->sky.dx=-48;l->sky.dz=32;
        }
        l->items=records+used;
        for(int i=0;i<h->count;i++){
            Marker *m=l->items+i;
            int old=!memcmp(header,"DLV1",4);
            if(!readLevelBytes(f,m,old?82:lit?sizeof *m:90,&sum))return 0;
            if(!lit){m->cast=m->receive=1;if(m->kind==LV_EMITTER)memset(m->text+52,0,12);}
            if(old){
                m->shape=m->base=m->layer=m->oddX=m->oddZ=0;
                m->radius=m->kind==LV_NPC?48:m->kind==LV_BOSS?10:6;
                m->tall=24;m->mask=31;
            }
        }
        used+=h->count;
        levelCount++;
    }
    if(lit){
        uint16_t count;
        if(!readLevelBytes(f,&count,2,&sum)||count>ISO_MODEL_LIMIT||(count&&count!=models))return 0;
        unsigned offset=0;
        for(int i=0;i<count;i++){
            if(!readLevelBytes(f,normalCount+i,2,&sum)||!normalCount[i]||normalCount[i]>ISO_FACE_LIMIT||offset+normalCount[i]>sizeof faceNormals)return 0;
            normalOffset[i]=offset;
            if(!readLevelBytes(f,faceNormals+offset,normalCount[i],&sum))return 0;
            offset+=normalCount[i];
        }
        for(unsigned i=0;i<offset;i++)if(faceNormals[i]>=27)return 0;
    }
    if(used!=header[3]||fread(&expected,4,1,f)!=1||expected!=sum||fgetc(f)!=EOF||ferror(f))return 0;
    for(int i=1;i<=required;i++)if(!lookupLevel(i))return 0;
    for(int i=0;i<levelCount;i++)if(!validateLevel(&catalog[i],models))return 0;
    levelChecksum=sum;
    return 1;
}
static int loadLevels(const char *path,int required,int models){
    levelCount=0;
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    int ok=decodeLevels(f,required,models);
    fclose(f);
    if(!ok)levelCount=0;
    return ok;
}
#endif
