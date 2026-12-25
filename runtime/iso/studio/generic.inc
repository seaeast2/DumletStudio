/* Default pure-generic core bindings when no game-specific native module
   (STUDIO_GAME_MODULE) is linked. Zero Wick Tide terrain/ground/combat code. */
#ifndef STUDIO_GENERIC_INC
#define STUDIO_GENERIC_INC
#include "physics.h"
#include "nodes.h"
enum { WALL_BIT=1, HERO_BIT=2, MOB_BIT=4, SHOT_BIT=8, SENSOR_BIT=16 };
static PhWorld physics;
static Marker *mobMarker[8];
static int debugPhysics;
typedef struct {
    NodeActor actor;
    int hp,color,clip,light,inside,policy;
} Watch;
static Watch watch[32];
static int guards,sealCount,attackSeal,guardExits;
static unsigned keysHeld;
static int groundTheme=-1,wallTime=-1;
static int lightMode;
static void clearTerrain(void){}
static int paintTerrain(int x,int z,int w,int h,int c){ (void)x;(void)z;(void)w;(void)h;(void)c;return 0; }
static int setMaterial(int x,int z,int w,int h,int c){ (void)x;(void)z;(void)w;(void)h;(void)c;return 0; }
static int blocked(int x,int z){ (void)x;(void)z;return 0; }
static uint32_t noise(unsigned v){ return v*1664525u+1013904223u; }
static int enterWatch(void){ guards=0;return 1; }
static void leaveWatch(void){ memset(watch,0,sizeof watch);guards=0; }
static void fixedWatch(void){}
static void contactWatch(void){}
static void buildContacts(void){ ph_reset(&physics);memset(mobMarker,0,sizeof mobMarker); }
static void moveBody(int *x,int *z,int dx,int dz){ *x+=dx;*z+=dz; }
static void moveActor(int *x,int *z,int dx,int dz,const Marker *m,int solid){
    (void)m;(void)solid;*x+=dx;*z+=dz;
}
static void syncActors(void){ ph_commit(&physics); }
static PhProbe playerProbe(void){ return (PhProbe){heroX,heroZ,6,0,24,HERO_BIT,31}; }
static PhProbe enemyProbe(int i){ return (PhProbe){mob[i].x,mob[i].z,6,0,24,MOB_BIT,31}; }
static int targetable(int i,int ranged){ (void)i;(void)ranged;return 0; }
static int clearStrike(PhProbe a,PhProbe b,int ranged){ (void)a;(void)b;(void)ranged;return 0; }
static int sealsClear(void){ return 1; }
static int attackTarget(int ranged){ (void)ranged;return -1; }
static int talkNear(int i){ (void)i;return 0; }
static int missileContact(int x,int z,int nx,int nz){ (void)x;(void)z;(void)nx;(void)nz;return 0; }
static void drawGround(void){}
static void contactShade(int x,int z,int r,int h,const Marker *m){ (void)x;(void)z;(void)r;(void)h;(void)m; }
static void missileShadows(void){}
static void floorSpans(IsoCanvas *canvas,int dynamic){ (void)canvas;(void)dynamic; }
static void lightFloor(void){}
static int baseTerrainType(int r,int c,int t){ (void)r;(void)c;(void)t;return 0; }
#endif
