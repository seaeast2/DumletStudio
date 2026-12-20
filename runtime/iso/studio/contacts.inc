#include "physics.h"
enum { WALL_BIT=1, HERO_BIT=2, MOB_BIT=4, SHOT_BIT=8, SENSOR_BIT=16 };
static PhWorld physics;
static Marker *mobMarker[8];
static int debugPhysics;
static PhProbe actorProbe(int x,int z,Marker *m,int enemy){
    int bottom=m?m->base:0;
    return (PhProbe){x,z,m?m->radius:6,bottom,bottom+(m?m->tall:24),
        m && m->layer?m->layer:enemy?MOB_BIT:HERO_BIT,m?m->mask:31};
}
static PhProbe playerProbe(void){return actorProbe(heroX,heroZ,startPoint,0);}
static PhProbe enemyProbe(int i){return actorProbe(mob[i].x,mob[i].z,mobMarker[i],1);}
static void indexActor(int id,PhProbe p){
    ph_set(&physics,id,(PhBody){p.x,p.z,p.x,p.z,p.r,p.bottom,p.top,p.layer,p.mask,PH_SENSOR});
}
static void syncActors(void){
    indexActor(64,playerProbe());
    for(int i=0;i<8;i++){
        if(mob[i].enabled>0)indexActor(65+i,enemyProbe(i));
        else ph_remove(&physics,65+i);
    }
    ph_commit(&physics);
}
static void buildContacts(void){
    ph_reset(&physics);
    memset(mobMarker,0,sizeof mobMarker);
    EACH_MARKER(i){
        Marker *m=level->items+i;
        if(m->kind!=LV_BOX && m->kind!=LV_TRIGGER && m->kind!=LV_NPC)continue;
        int sensor=m->kind!=LV_BOX,x=siteX+m->x,z=siteZ+m->z;
        int circle=m->kind==LV_NPC || m->shape==1;
        PhBody b={x-m->w,z-m->h,x+m->w+m->oddX,z+m->h+m->oddZ,0,m->base,m->base+m->tall,
              m->layer?m->layer:sensor?SENSOR_BIT:WALL_BIT,m->mask,sensor?PH_SENSOR:PH_SOLID};
        if(circle){b.x=b.right=x;b.z=b.back=z;b.r=m->radius;}
        ph_set(&physics,i,b);
    }
}
static int blocked(int x,int z){
    if(x<MARGIN||x>WIDTH-MARGIN||z<MARGIN||z>LENGTH-MARGIN)return 1;
    PhProbe p=actorProbe(x,z,startPoint,0);
    return ph_overlap(&physics,p,PH_SOLID)>0;
}
static void moveActor(int *x,int *z,int dx,int dz,Marker *m,int enemy){
    PhProbe p=actorProbe(*x,*z,m,enemy);
    int targetX=clamp(*x+dx,MARGIN,WIDTH-MARGIN);
    int targetZ=clamp(*z+dz,MARGIN,LENGTH-MARGIN);
    if(ph_move(&physics,&p,targetX-*x,targetZ-*z)){
        *x=clamp(p.x,MARGIN,WIDTH-MARGIN);*z=clamp(p.z,MARGIN,LENGTH-MARGIN);
    }
}
static void moveBody(int *x,int *z,int dx,int dz){moveActor(x,z,dx,dz,startPoint,0);}
static int solid(const Marker *m){return m->kind==LV_BOX && !(opened&(1u<<m->a));}
static int talkNear(int id){
    if(!level || level->items[id].kind!=LV_NPC)return 0;
    PhProbe p=playerProbe();p.r=0;
    int n=ph_overlap(&physics,p,PH_SENSOR);
    for(int i=0;i<n;i++)if(physics.hits[i].id==id)return 1;
    return 0;
}
static int clearStrike(PhProbe src,PhProbe dst,int ranged){
    if(!(src.mask&dst.layer)||!(src.layer&dst.mask)||src.top<=dst.bottom||dst.top<=src.bottom)return 0;
    if(ranged){
        if(!(dst.mask&SHOT_BIT))return 0;
        src.layer=SHOT_BIT;
        src.bottom=clamp(14,src.bottom,src.top-1);
        src.top=src.bottom+1;
        if(src.bottom>=dst.top || src.top<=dst.bottom)return 0;
    }
    return ph_ray(&physics,src,dst.x,dst.z)==0;
}
static int targetable(int i,int ranged){return clearStrike(playerProbe(),enemyProbe(i),ranged);}
static int attackTarget(int ranged){
    int best=-1,d=INT_MAX;
    for(int i=0;i<8;i++)if(mob[i].enabled>0){
        int a=dist(mob[i].x,mob[i].z);
        if(a<d && targetable(i,ranged)){d=a;best=i;}
    }
    return best;
}
static int wallTime;
static int missileContact(int x,int z,int endX,int endZ){
    wallTime=-1;
    PhProbe p={x,z,4,10,11,SHOT_BIT,31};
    int n=ph_sweep(&physics,p,endX-x,endZ-z,PH_BOTH,0);
    for(int i=0;i<n;i++){
        int id=physics.hits[i].id;
        if(id==64)return 2;
        if(physics.body[id].kind==PH_SOLID){wallTime=physics.hits[i].time;return 1;}
    }
    return endX<MARGIN||endZ<MARGIN||endX>WIDTH-MARGIN||endZ>LENGTH-MARGIN;
}
