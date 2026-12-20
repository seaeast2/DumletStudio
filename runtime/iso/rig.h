#ifndef STUDIO_RIG_H
#define STUDIO_RIG_H
#include "iso.h"
enum { SK_IDLE,SK_WALK,SK_ATTACK,SK_SKILL,SK_HIT,SK_DIE,SK_DASH,SK_ACTIONS };
enum { SK_HAND,SK_SHIELD,SK_STRING,SK_SOCKETS,SK_BONES=32,SK_SETS=3,SK_MODELS=ISO_MODEL_LIMIT };
typedef struct { int r[3][3],t[3]; } SkMatrix;
typedef struct { const unsigned char *keys; unsigned char frames,loop,tracks; } SkClip;
typedef struct {
    unsigned char *bytes;
    unsigned length,bones,parent[SK_BONES],socket[SK_SOCKETS];
    SkMatrix rest[SK_BONES],inverse[SK_BONES];
    SkClip clips[SK_SETS][SK_ACTIONS];
    const unsigned char *weights[SK_MODELS];
    unsigned vertices[SK_MODELS];
} SkRig;
typedef struct {
    IsoPoint points[ISO_VERTEX_LIMIT];
    SkMatrix sockets[SK_SOCKETS];
    SkMatrix legs[2];
    const SkClip *clip;
    int model,frame;
} SkPose;
void sk_free(SkRig *rig);
int sk_load(SkRig *rig,const char *path,const char *bank,const IsoMesh *models,unsigned count);
int sk_sample(const SkRig *rig,SkPose *pose,const IsoMesh *model,int id,int set,int action,int time);
int sk_rest(const SkRig *rig,SkPose *pose,const IsoMesh *model,int id);
#endif
