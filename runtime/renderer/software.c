#include "backend.h"
#include <string.h>

static void softwareMesh(IsoCanvas *canvas,int perspective,const MeshDraw *d){
    const IsoMesh *mesh=d->mesh;
    IsoMesh posed;
    if(d->posed_vertices){
        posed=*mesh;
        posed.v=(IsoPoint *)d->posed_vertices;
        mesh=&posed;
    }
    (perspective?iso_perspective:iso_draw)(canvas,mesh,d->x,d->y,d->z,d->size,
                                         d->turn,d->stride,d->flash);
}
static void softwareBegin(IsoCanvas *canvas,FrameDesc f){
    (void)f;
    memset(canvas->z,0x80,sizeof canvas->z);
}
static void softwareParticles(FxWorld *fx,IsoCanvas *canvas,int x,int z){
    fx_draw(fx,canvas,x,z,0);
}
const RenderBackend softwareBackend={
    .begin=softwareBegin,.mesh=softwareMesh,.particles=softwareParticles
};
