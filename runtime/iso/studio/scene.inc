static PhProbe before;
static int sceneOpen(int id,int x,int z){
    Level *next=lookupLevel(id);
    if(!next||x<0||x>=WIDTH||z<0||z>=LENGTH)return fault("invalid scene");
    leaveWatch();
    level=next;siteX=x;siteZ=z;opened=0;
    startPoint=markerOf(level,LV_START,0);
    memset(mob,0,sizeof mob);
    memset(shot,0,sizeof shot);impactTags=0;
    buildContacts();
    resetView();
    if(!enterWatch())return fault("node initialization");
    return guards;
}
static int markerValue(int id,int index,int field){
    Level *l=id?lookupLevel(id):level;
    if(!l)return -1;
    if(index==-2)return l->info.quay;
    if(index<0)return l->info.count;
    if(index>=l->info.count)return -1;
    Marker *m=l->items+index;
    switch(field){
    case 0:return m->kind;
    case 1:return m->x;
    case 2:return m->z;
    case 3:return m->a;
    case 4:return m->b;
    case 5:return m->c;
    case 6:return m->d;
    case 7:return m->w;
    case 8:return m->h;
    }
    return fault("marker field");
}
static int putBody(int id,int x,int z,int marker,int enabled){
    if(abs(x)>8192||abs(z)>8192||!level||marker>=level->info.count)return fault("body");
    if(id<0){heroX=x;heroZ=z;return 0;}
    if(id>=8)return fault("body slot");
    mob[id].x=x;mob[id].z=z;mob[id].enabled=enabled;
    mobMarker[id]=marker<0?NULL:level->items+marker;
    return 0;
}
static int slide(int id,int x,int z){
    if(id<0)moveBody(&heroX,&heroZ,x,z);
    else if(id<8)moveActor(&mob[id].x,&mob[id].z,x,z,mobMarker[id],1);
    else return fault("slide slot");
    return 0;
}
static int addWall(int id,int x,int z,int halfX,int halfZ,int height){
    if((unsigned)id>=PH_STATIC-32)return fault("wall slot");
    if(!halfX&&!halfZ&&!height){ph_remove(&physics,32+id);return 0;}
    if(halfX<1||halfZ<1||height<1)return fault("wall bounds");
    ph_set(&physics,32+id,(PhBody){x-halfX,z-halfZ,x+halfX,z+halfZ,0,0,height,WALL_BIT,31,PH_SOLID});
    return 0;
}
static int openGate(int id){
    if(id<1||id>15)return fault("gate");
    opened|=1u<<id;
    EACH_MARKER(i)if(level->items[i].kind==LV_BOX && level->items[i].a==id)ph_remove(&physics,i);
    ph_commit(&physics);
    return 0;
}
static int contactBegin(void){
    before=playerProbe();fixedWatch();simulateFx();return 0;
}
static int contactEnd(int action){
    int n=ph_events(&physics,64,before,heroX,heroZ);
    unsigned mask=0;
    for(int j=0;j<n;j++){
        PhEvent e=physics.events[j];
        if(e.id<32 && e.phase==PH_ENTER && level->items[e.id].kind==LV_TRIGGER)mask|=1u<<e.id;
    }
    attackSeal=action;contactWatch();
    return mask;
}
static int emitShot(int x,int z,int dx,int dz,int ttl){
    if(ttl<1||ttl>32767)return fault("projectile lifetime");
    for(int i=0;i<48;i++)if(!shot[i].ttl){
        shot[i]=(Missile){x*4,z*4,dx,dz,ttl,0,0,0};return i;
    }
    return -1;
}
static int stepShots(void){
    impactTags=0;
    int hits=0;
    for(int i=0;i<48;i++)if(shot[i].ttl){
        int x=shot[i].x/4,z=shot[i].z/4;
        shot[i].ttl--;shot[i].x+=shot[i].dx;shot[i].z+=shot[i].dz;
        int impact=missileContact(x,z,shot[i].x/4,shot[i].z/4);
        if(impact==1 && wallTime>=0)
            scatter(x+(shot[i].x/4-x)*wallTime/65536,10,z+(shot[i].z/4-z)*wallTime/65536,HIT_SPARK,6);
        if(impact)shot[i].ttl=0;
        if(impact==2){hits++;impactTags|=1u<<shot[i].tag;}
    }
    return hits;
}
