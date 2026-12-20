#ifndef STUDIO_PHYSICS_H
#define STUDIO_PHYSICS_H
#include <stdint.h>

// World units. IDs 0..63 are static, 64..127 dynamic. Zero-width boxes
// represent segments. A circle has coincident endpoints and a radius.
enum { PH_STATIC=64, PH_MAX=128, PH_ONE=65536, PH_CELLS=256 };
enum { PH_ENTER=1, PH_STAY, PH_LEAVE };
enum { PH_SOLID=1, PH_SENSOR=2, PH_BOTH=3 };
enum { PH_BAD_ID=1, PH_BAD_SHAPE=2, PH_STUCK=4, PH_BAD_PATH=8 };
typedef struct {
    int x,z,right,back,r,bottom,top;
    unsigned layer,mask,kind;
} PhBody;
typedef struct { int id,time,nx,nz; } PhHit;
typedef struct { int x,z,r,bottom,top; unsigned layer,mask; } PhProbe;
typedef struct { int id,phase; } PhEvent;
typedef struct {
    PhBody body[PH_MAX];
    uint64_t grid[2][PH_CELLS],active[2],pending[2],inside[64];
    PhHit hits[PH_MAX];
    PhEvent events[128];
    int count,eventCount;
    unsigned errors;
} PhWorld;
void ph_reset(PhWorld *w);
int ph_set(PhWorld *w,int id,PhBody body);
void ph_remove(PhWorld *w,int id);
void ph_commit(PhWorld *w);
// All queries replace hits, ordered by Q16 time then ID. Results are valid
// until the next query. A negative return is an invalid request.
int ph_sweep(PhWorld *w,PhProbe p,int dx,int dz,unsigned kinds,int brute);
int ph_overlap(PhWorld *w,PhProbe p,unsigned kinds);
int ph_ray(PhWorld *w,PhProbe p,int x,int z);
int ph_move(PhWorld *w,PhProbe *p,int dx,int dz);
// One dynamic visitor against static sensors. Dispatch events before commit.
int ph_events(PhWorld *w,int visitor,PhProbe from,int x,int z);
#endif
