#ifndef STUDIO_BACKEND_H
#define STUDIO_BACKEND_H
#include "renderer.h"

typedef struct {
    void (*begin)(IsoCanvas *,FrameDesc);
    void (*models)(IsoCanvas *,FrameDesc);
    int (*end)(IsoCanvas *,FrameDesc);
    void (*mesh)(IsoCanvas *,int,const MeshDraw *);
    void (*quads)(const QuadBatch *);
    void (*particles)(FxWorld *,IsoCanvas *,int,int);
} RenderBackend;
extern const RenderBackend softwareBackend,gles11Backend;
struct Renderer {
    const RenderBackend *backend;
    IsoCanvas *canvas;
    FrameDesc frame;
    int context;
    enum { CLOSED, READY, BACKGROUND, MODELS, FINISHED, FAILED } state;
};
#endif
