#ifndef STUDIO_GLES_H
#define STUDIO_GLES_H
#include "iso.h"
/* ES 1.1 Common-Lite API. Draw the RGB565 background, submit meshes,
   then draw the transparent-keyed overlay and present. */
#define ISO_CLEAR_KEY 0xf81f
int iso_gl_open(void);
/* Submitted mesh addresses and face/vertex data stay immutable until close. */
unsigned iso_gl_cache_bytes(void);
void iso_gl_close(void);
void iso_gl_perspective(void);
void iso_gl_begin(IsoCanvas *canvas);
void iso_gl_mesh(const IsoMesh *m,int x,int y,int z,int size,int turn,int stride,int flash);
/* Dynamic positions bypass the immutable cache and use the existing scratch batch. */
void iso_gl_dynamic(const IsoMesh *m,const IsoPoint *points,int x,int y,int z,int size,int turn,int flash);
void iso_gl_transient(const IsoMesh *m,int x,int y,int z,int size,int turn,int stride,int flash);
int iso_gl_end(IsoCanvas *canvas);
typedef struct { int x,y,z; uint8_t r,g,b,a; } IsoFxVertex;
void iso_gl_particles(const IsoFxVertex *v,int alpha,int add);
#endif
