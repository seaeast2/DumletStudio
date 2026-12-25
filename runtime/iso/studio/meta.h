#ifndef STUDIO_META_H
#define STUDIO_META_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { META_MAX_STAGES=64, META_MAX_ENTRIES=1024 };
typedef struct {
    int16_t id, cam_valid;
    int16_t cam_x, cam_y, cam_z, cam_yaw, cam_pitch, cam_fov, cam_near, cam_far;
    uint16_t first, count;
} StageMeta;
typedef struct {
    int16_t kind, x, y, z, p0, p1, p2, p3;
} StageMetaEntry;

static StageMeta stageMetas[META_MAX_STAGES];
static StageMetaEntry stageMetaEntries[META_MAX_ENTRIES];
static int stageMetaCount, stageMetaEntryCount;

static int loadStageMeta(const char *path){
    stageMetaCount=stageMetaEntryCount=0;
    FILE *f=fopen(path,"rb");
    if(!f)return 1; /* optional */
    char magic[4];
    uint16_t counts[2];
    if(fread(magic,1,4,f)!=4 || memcmp(magic,"DST1",4) ||
       fread(counts,2,2,f)!=2 || counts[0]>META_MAX_STAGES || counts[1]>META_MAX_ENTRIES){
        fclose(f);return 0;
    }
    int ok=fread(stageMetas,sizeof(StageMeta),counts[0],f)==counts[0] &&
           fread(stageMetaEntries,sizeof(StageMetaEntry),counts[1],f)==counts[1] &&
           fgetc(f)==EOF;
    fclose(f);
    if(!ok)return 0;
    stageMetaCount=counts[0];
    stageMetaEntryCount=counts[1];
    return 1;
}
static const StageMeta *findStageMeta(int id){
    for(int i=0;i<stageMetaCount;i++)if(stageMetas[i].id==id)return &stageMetas[i];
    return NULL;
}
static int stageCameraValue(int id,int field){
    const StageMeta *m=findStageMeta(id);
    if(!m)return 0;
    switch(field){
    case 0:return m->cam_valid;
    case 1:return m->cam_x;
    case 2:return m->cam_y;
    case 3:return m->cam_z;
    case 4:return m->cam_yaw;
    case 5:return m->cam_pitch;
    case 6:return m->cam_fov;
    case 7:return m->cam_near;
    case 8:return m->cam_far;
    }
    return 0;
}
static int stageItemValue(int id,int index,int field){
    const StageMeta *m=findStageMeta(id);
    if(!m)return index<0?0:-1;
    if(index<0)return m->count;
    if(index>=m->count)return -1;
    const StageMetaEntry *e=&stageMetaEntries[m->first+index];
    switch(field){
    case 0:return e->kind;
    case 1:return e->x;
    case 2:return e->y;
    case 3:return e->z;
    case 4:return e->p0;
    case 5:return e->p1;
    case 6:return e->p2;
    case 7:return e->p3;
    }
    return -1;
}
#endif
