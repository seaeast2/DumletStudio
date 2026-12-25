#ifndef STUDIO_ISO_H
#define STUDIO_ISO_H
enum { ISO_MODEL_LIMIT=96, ISO_VERTEX_LIMIT=4096, ISO_FACE_LIMIT=8192, ISO_TEX_LIMIT=256 };
enum { ISO_TURN_FINE=0x10000 };
enum { ISO_TEX_ALPHA=1 };
#include <stdint.h>
#include <stdio.h>
/* 320x240 renderer. World +z points toward the camera.
   Mesh coordinates are signed Q7, y up. A turn is 16 steps (or ISO_TURN_FINE|0..255). */
typedef struct {
    int active;
    int x,y,z;        /* eye offset from focus (camX, 0, camZ) */
    int yaw,pitch;    /* half-degrees; pitch negative looks down toward -Z */
    int fov_y;        /* vertical FOV in degrees (20..120) */
    int near_z,far_z; /* clip range in world units */
} IsoCamera;
typedef struct { uint16_t rgb[240][320]; int16_t z[240][320]; } IsoCanvas;
typedef struct { int16_t x,y,z; } IsoPoint;
typedef struct { uint16_t a,b,c,color; } IsoFace;
typedef struct { uint16_t u,v; } IsoUV; /* Normalized 0..65535 -> 0.0..1.0 */
typedef struct {
    unsigned nv,nf;
    IsoPoint *v;
    IsoFace *f;
    IsoUV *uv;                 /* Optional per-face-corner UVs (length nf*3) */
    uint16_t *tex;             /* Optional embedded RGB565 (or RGBA4444) texture */
    uint16_t tex_w,tex_h,tex_flags;
} IsoMesh;
int iso_read(FILE *in,IsoMesh *mesh);
void iso_free(IsoMesh *mesh);
void iso_turn_sc(int turn,int *s,int *c);
void iso_camera_set(const IsoCamera *cam);
const IsoCamera *iso_camera_get(void);
void iso_draw(IsoCanvas *dst,const IsoMesh *mesh,int x,int y,int z,int size,int turn,int stride,int flash);
/* Offsets from the focus point. Return 0 outside the depth range. */
int iso_project(int x,int y,int z,IsoPoint *out);
void iso_perspective(IsoCanvas *dst,const IsoMesh *mesh,int x,int y,int z,int size,int turn,int stride,int flash);
#endif
