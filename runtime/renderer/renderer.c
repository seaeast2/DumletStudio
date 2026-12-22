#include "backend.h"
#include "../iso/gles.h"

static Renderer device;

Renderer *renderer_open(IsoCanvas *canvas,int request_es,int require_es){
    if(!canvas||device.state!=CLOSED)return NULL;
    int context=request_es&&iso_gl_open();
    if(require_es&&!context)return NULL;
    device=(Renderer){.canvas=canvas,.context=context,.state=READY};
    return &device;
}
int renderer_has_es(const Renderer *r){return r&&r->context;}
int renderer_begin(Renderer *r,FrameDesc f){
    if(!r||r->state!=READY||(unsigned)f.mode>RENDER_RESIDENT||
       (unsigned)f.mesh_path>ISO_MESH_MERGED||(f.mode!=RENDER_CPU&&!r->context))return 0;
#ifdef _CAANOO_
    if(f.capture_only&&f.mode!=RENDER_CPU)return 0;
#endif
    r->frame=f;
    r->backend=f.mode==RENDER_CPU?&softwareBackend:&gles11Backend;
    r->state=BACKGROUND;
    r->backend->begin(r->canvas,f);
    return 1;
}
int renderer_begin_models(Renderer *r){
    if(!r||r->state!=BACKGROUND)return 0;
    if(r->backend->models)r->backend->models(r->canvas,r->frame);
    r->state=MODELS;
    return 1;
}
int renderer_draw_mesh(Renderer *r,const MeshDraw *d){
    if(!r||r->state!=MODELS||!d||!d->mesh||(d->posed_vertices&&d->stride))return 0;
    const IsoMesh *m=d->mesh;
    if(!m->nv||m->nv>ISO_VERTEX_LIMIT||m->nf>ISO_FACE_LIMIT||
       (!d->posed_vertices&&!m->v)||(m->nf&&!m->f))return 0;
    r->backend->mesh(r->canvas,r->frame.perspective,d);
    return 1;
}
int renderer_draw_quads(Renderer *r,const QuadBatch *b){
    if(!r||(r->state!=BACKGROUND&&r->state!=MODELS)||r->frame.mode!=RENDER_RESIDENT||
       !b||!b->vertices||!b->count||b->count>ISO_BATCH_QUADS||(unsigned)b->blend>ISO_ADD)return 0;
    r->backend->quads(b);
    return 1;
}
int renderer_draw_particles(Renderer *r,FxWorld *fx,int cx,int cz){
    if(!r||r->state!=MODELS||!fx)return 0;
    r->backend->particles(fx,r->canvas,cx,cz);
    return 1;
}
int renderer_end(Renderer *r){
    if(!r)return 0;
    if(r->state==BACKGROUND&&!renderer_begin_models(r))return 0;
    if(r->state!=MODELS)return 0;
    if(r->backend->end&&!r->backend->end(r->canvas,r->frame)){
        r->state=FAILED;
        return 0;
    }
    r->state=r->frame.capture_only?READY:FINISHED;
    return 1;
}
int renderer_pending(const Renderer *r){return r&&r->state==FINISHED;}
int renderer_present(Renderer *r,int (*display)(void)){
    if(!renderer_pending(r))return 0;
    /* Caanoo EGL already swapped in end. PC readback still needs SDL. */
#ifdef _CAANOO_
    if(r->frame.mode==RENDER_CPU)
#endif
    if(!display||!display()){r->state=FAILED;return 0;}
    r->state=READY;
    return 1;
}
void renderer_abort(Renderer *r){
    if(!r||r->state==CLOSED)return;
    if(r->context)iso_gl_discard();
    if(r->state!=FAILED)r->state=READY;
}
void renderer_close(Renderer *r){
    if(!r||r->state==CLOSED)return;
    if(r->context)iso_gl_close();
    *r=(Renderer){0};
}
