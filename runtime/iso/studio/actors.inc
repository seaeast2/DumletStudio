// Native scene bindings. Scene instances use a separate, suspended interpreter.
#include "nodes.h"
typedef struct {
    NodeActor actor;
    int hp,color,clip,light,inside,policy;
} Watch;
static Watch watch[32];
static int guards,sealCount,attackSeal,guardExits;
static unsigned keysHeld;
static int watchService(NodeActor *a,int op,int b,int c){
    int i=a->record->index;
    Watch *w=watch+i;
    Marker *m=level->items+i;
    switch(op){
    case 1:
        if((unsigned)b>999||(unsigned)c>1)return -1;
        w->hp=b;w->color=c;break;
    case 2:{
        int j=nodeResolve(a,level,b);
        if(j<0)return -1;
        unsigned bit=1u<<level->items[j].a;
        keysHeld|=bit;opened|=bit;
        ph_remove(&physics,j);ph_commit(&physics);
        triggerEffect(siteX+level->items[j].x,siteZ+level->items[j].z);
        break;
    }
    case 3:scatter(siteX+m->x,clamp(b,0,64),siteZ+m->z,c?ICE:EMBER,12);break;
    case 4:guardExits++;break;
    case 5:if((unsigned)b>3)return -1;w->policy=b;break;
    case 6:w->clip=clamp(c,0,6);break;
    case 7:w->light=clamp(c,0,30);break;
    default:return -1;
    }
    return 0;
}
static void leaveWatch(void){
    if(guards)for(int i=0;i<32;i++)nodeDestroy(&watch[i].actor);
    memset(watch,0,sizeof watch);
    guards=sealCount=attackSeal=keysHeld=0;
    nodeReleaseCode();
}
static int enterWatch(void){
    if(!level)return 1;
    EACH_MARKER(j)if(level->items[j].kind==LV_BOX && level->items[j].d>0)
        sealCount|=1<<level->items[j].a;
    for(unsigned i=0;i<nodes.count;i++){
        NodeRecord *r=nodes.rows+i;
        if(r->scene!=level->info.id)continue;
        if(!guards && !nodeNextScene())return 0;
        guards++;
        NodeActor *a=&watch[r->index].actor;
        if(!nodeCreate(a,r,watchService)&&!a->failed)return 0;
    }
    return !sealCount||guards;
}
static int sealsClear(void){return (keysHeld&sealCount)==(unsigned)sealCount;}
static void fixedWatch(void){
    if(!guards)return;
    EACH_MARKER(i){
        Watch *w=watch+i;
        if(!w->actor.vm)continue;
        if(w->light)w->light--;
        if(w->clip)w->clip--;
        nodeEvent(&w->actor,0);
    }
}
static void contactWatch(void){
    if(!guards)return;
    int nearest=-1,best=INT_MAX;
    EACH_MARKER(i){
        Watch *w=watch+i;
        if(!w->actor.vm)continue;
        int inside=talkNear(i);
        if(inside && !w->inside)nodeEvent(&w->actor,1);
        w->inside=inside;
        Marker *m=level->items+i;
        int d=dist(siteX+m->x,siteZ+m->z);
        if(inside && w->hp && d<best){nearest=i;best=d;}
    }
    if(attackSeal && nearest>=0)nodeEvent(&watch[nearest].actor,2);
    attackSeal=0;
}
