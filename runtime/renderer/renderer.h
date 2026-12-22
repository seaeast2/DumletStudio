#ifndef STUDIO_RENDERER_H
#define STUDIO_RENDERER_H
#include "../iso/iso.h"
#include "../iso/fx.h"
#include "../iso/batches.h"

typedef struct Renderer Renderer;
typedef struct {
    const IsoMesh *mesh;             /* final LOD faces and instance colors */
    const IsoPoint *posed_vertices;  /* optional, in mesh index order */
    int transient_faces;
    int x,y,z,size,turn,stride,flash;
} MeshDraw;

/* All inputs are borrowed for the call. Only an unchanged asset may be cached. */
int renderer_draw_mesh(Renderer *r,const MeshDraw *draw);

typedef enum { RENDER_CPU, RENDER_STREAM, RENDER_RESIDENT } RenderMode;
typedef struct {
    RenderMode mode;
    int perspective,mesh_path,capture_only;
} FrameDesc;
typedef struct {
    unsigned texture;
    const IsoQuadVertex *vertices;
    unsigned count;
    int world,blend;
} QuadBatch;

/* One ISO device and one image. The platform owns the image and SDL display. */
Renderer *renderer_open(IsoCanvas *canvas,int request_es,int require_es);
int renderer_has_es(const Renderer *r);
int renderer_begin(Renderer *r,FrameDesc frame);
int renderer_begin_models(Renderer *r);
int renderer_draw_quads(Renderer *r,const QuadBatch *batch);
int renderer_draw_particles(Renderer *r,FxWorld *fx,int cx,int cz);
int renderer_end(Renderer *r);
int renderer_pending(const Renderer *r);
int renderer_present(Renderer *r,int (*display)(void));
void renderer_abort(Renderer *r);
void renderer_close(Renderer *r);
#endif
