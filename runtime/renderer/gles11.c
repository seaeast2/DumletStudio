#include "backend.h"
#include "../iso/gles.h"

static void glesMesh(IsoCanvas *canvas,int perspective,const MeshDraw *d){
    (void)canvas;(void)perspective;
    if(d->posed_vertices)
        iso_gl_dynamic(d->mesh,d->posed_vertices,d->x,d->y,d->z,d->size,d->turn,d->flash);
    else if(d->transient_faces)
        iso_gl_transient(d->mesh,d->x,d->y,d->z,d->size,d->turn,d->stride,d->flash);
    else
        iso_gl_mesh(d->mesh,d->x,d->y,d->z,d->size,d->turn,d->stride,d->flash);
}
static void glesBegin(IsoCanvas *canvas,FrameDesc f){
    (void)canvas;
    if(f.mode==RENDER_RESIDENT)iso_gl_clear();
}
static void glesModels(IsoCanvas *canvas,FrameDesc f){
    iso_gl_mesh_path(f.mode==RENDER_RESIDENT&&f.perspective?f.mesh_path:ISO_MESH_STANDARD);
    if(f.mode==RENDER_RESIDENT)iso_gl_models(f.perspective);
    else{
        iso_gl_begin(canvas);
        if(f.perspective)iso_gl_perspective();
    }
}
static int glesEnd(IsoCanvas *canvas,FrameDesc f){
    return f.mode==RENDER_RESIDENT?iso_gl_present(canvas):iso_gl_end(canvas);
}
static void glesQuads(const QuadBatch *b){
    iso_gl_quads(b->texture,b->vertices,b->count,b->world,b->blend);
}
static void glesParticles(FxWorld *fx,IsoCanvas *canvas,int x,int z){
    fx_draw(fx,canvas,x,z,1);
}
const RenderBackend gles11Backend={
    .begin=glesBegin,.models=glesModels,.end=glesEnd,
    .mesh=glesMesh,.quads=glesQuads,.particles=glesParticles
};
