#ifndef STUDIO_ISO_H
#define STUDIO_ISO_H
enum { ISO_MODEL_LIMIT=96, ISO_VERTEX_LIMIT=4096, ISO_FACE_LIMIT=8192 };
#include <stdint.h>
#include <stdio.h>
/* 320x240 renderer. World +z points toward the camera.
   Mesh coordinates are signed Q7, y up. A turn is 16 steps. */
typedef struct { uint16_t rgb[240][320]; int16_t z[240][320]; } IsoCanvas;
typedef struct { int16_t x,y,z; } IsoPoint;
typedef struct { uint16_t a,b,c,color; } IsoFace;
typedef struct { unsigned nv,nf; IsoPoint *v; IsoFace *f; } IsoMesh;
int iso_read(FILE *in,IsoMesh *mesh);
void iso_free(IsoMesh *mesh);
void iso_draw(IsoCanvas *dst,const IsoMesh *mesh,int x,int y,int z,int size,int turn,int stride,int flash);
/* Offsets from the focus point. Return 0 outside the depth range. */
int iso_project(int x,int y,int z,IsoPoint *out);
void iso_perspective(IsoCanvas *dst,const IsoMesh *mesh,int x,int y,int z,int size,int turn,int stride,int flash);
#endif
