#ifndef STUDIO_GLES_H
#define STUDIO_GLES_H
#include "iso.h"
#include "batches.h"
void iso_gl_discard(void);
/* ES 1.1 Common-Lite API. Draw the RGB565 background, submit meshes,
   then draw the transparent-keyed overlay and present. */
int iso_gl_open(void);
/* Submitted mesh addresses and face/vertex data stay immutable until close. */
unsigned iso_gl_cache_bytes(void);
void iso_gl_mesh_path(int path);
IsoMeshCost iso_gl_mesh_cost(void);
void iso_gl_close(void);
void iso_gl_perspective(void);
void iso_gl_begin(IsoCanvas *canvas);
void iso_gl_mesh(const IsoMesh *m,int x,int y,int z,int size,int turn,int stride,int flash);
/* Dynamic positions bypass the immutable cache and use the existing scratch batch. */
void iso_gl_dynamic(const IsoMesh *m,const IsoPoint *points,int x,int y,int z,int size,int turn,int flash);
void iso_gl_transient(const IsoMesh *m,int x,int y,int z,int size,int turn,int stride,int flash);
int iso_gl_end(IsoCanvas *canvas);
/* Resident textures. Coordinates are Q16 UVs. A quad is TL, TR, BL, BR.
   Screen batches use pixel coordinates, ground batches use world coordinates
   relative to the camera with the current perspective matrix. */
unsigned iso_gl_texture(int w,int h,int alpha,const uint16_t *data);
void iso_gl_patch(unsigned texture,int x,int y,int w,int h,int alpha,const uint16_t *data);
void iso_gl_release(unsigned texture);
void iso_gl_quads(unsigned texture,const IsoQuadVertex *v,unsigned count,int world,int blend);
void iso_gl_clear(void);
void iso_gl_models(int perspective);
void iso_gl_set_fog(int rgb24,int on);
int iso_gl_present(IsoCanvas *canvas);
void iso_gl_particles(const IsoFxVertex *v,int alpha,int add);
#endif
