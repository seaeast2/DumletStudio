#ifndef ISO_BATCHES_H
#define ISO_BATCHES_H
#include <stdint.h>
#define ISO_CLEAR_KEY 0xf81f
enum { ISO_MESH_STANDARD, ISO_MESH_FLAT, ISO_MESH_MERGED };
typedef struct {unsigned draws,vertices;} IsoMeshCost;
typedef struct { int16_t x,y,z,pad; int32_t u,v; uint8_t r,g,b,a; } IsoQuadVertex;
enum { ISO_OPAQUE, ISO_ALPHA, ISO_ADD };
enum { ISO_BATCH_QUADS=512 };
typedef struct { int x,y,z; uint8_t r,g,b,a; } IsoFxVertex;
#endif
