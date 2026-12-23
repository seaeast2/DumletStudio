#ifndef STUDIO_STATIC_INTERNAL
#define STUDIO_STATIC_INTERNAL
#include "backend.h"
#include "scenery.h"

enum { MAX_SURFACES=64, MAX_MAPS=16 };
typedef struct {
    unsigned nv,ni,map,vertex,index;
    float center[3],half[3];
    int visible;
    float *coords; /* xyz block, then uv block */
    uint16_t *indices;
} Surface;
typedef struct {
    uint16_t *rgb;
    unsigned repeat,texture;
} Map;
struct Scenery {
    unsigned count,maps;
    float eye[3],fov,yaw;
    Surface surfaces[MAX_SURFACES];
    Map images[MAX_MAPS];
    StaticCost cost;
    int prepared;
    void *scratch;
};
int static_upload(Scenery *,int);
void static_discard(Scenery *);
void static_gl(Scenery *,const StaticCamera *);
void static_cpu(IsoCanvas *,Scenery *,const StaticCamera *);
#endif
