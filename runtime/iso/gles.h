#ifndef STUDIO_GLES_H
#define STUDIO_GLES_H
#include "iso.h"
/* ES 1.1 Common-Lite API. Draw the RGB565 background, submit meshes,
   then draw the transparent-keyed overlay and present. */
#define ISO_CLEAR_KEY 0xf81f
int iso_gl_open(void);
/* Submitted mesh addresses and face/vertex data stay immutable until close. */
unsigned iso_gl_cache_bytes(void);
enum { ISO_MESH_STANDARD, ISO_MESH_FLAT, ISO_MESH_MERGED };
typedef struct {unsigned draws,vertices;} IsoMeshCost;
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
typedef struct { int16_t x,y,z,pad; int32_t u,v; uint8_t r,g,b,a; } IsoQuadVertex;
enum { ISO_OPAQUE, ISO_ALPHA, ISO_ADD };
enum { ISO_BATCH_QUADS=512 };
unsigned iso_gl_texture(int w,int h,int alpha,const uint16_t *data);
void iso_gl_patch(unsigned texture,int x,int y,int w,int h,int alpha,const uint16_t *data);
void iso_gl_release(unsigned texture);
void iso_gl_quads(unsigned texture,const IsoQuadVertex *v,unsigned count,int world,int blend);
void iso_gl_clear(void);
void iso_gl_models(int perspective);
int iso_gl_present(IsoCanvas *canvas);
typedef struct { int x,y,z; uint8_t r,g,b,a; } IsoFxVertex;
void iso_gl_particles(const IsoFxVertex *v,int alpha,int add);
#endif
