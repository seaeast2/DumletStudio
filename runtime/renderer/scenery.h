#ifndef STUDIO_SCENERY_H
#define STUDIO_SCENERY_H
#include "renderer.h"

typedef struct Scenery Scenery;
typedef struct {
    float view[16],projection[16];
} StaticCamera;
enum { STATIC_ARRAY, STATIC_PREFER_VBO, STATIC_REQUIRE_VBO };
typedef struct { unsigned draws,vertex_bytes,texture_bytes,vbos; } StaticCost;

Scenery *scenery_read(const char *file);
int scenery_prepare(Renderer *,Scenery *,int policy);
int renderer_draw_scenery(Renderer *,Scenery *,const StaticCamera *);
void scenery_camera(const Scenery *,StaticCamera *,int x,int y,int z,int yaw);
void scenery_pitch(StaticCamera *,int half_degrees);
StaticCost scenery_cost(const Scenery *);
void scenery_release(Scenery *);
void scenery_free(Scenery *);
#endif
