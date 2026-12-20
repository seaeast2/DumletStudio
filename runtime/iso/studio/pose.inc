static void dynamicDetail(int id,const IsoPoint *points,int x,int y,int z,int size,int dir,int flash,int slot){
    const IsoMesh *base=slot<0?model+id:detailModel(id,y,z,size,enemyTier+slot,NULL,poseCeiling);
    const IsoMesh *m=lightMesh(base,id,x,y+size/2,z,dir);
    detailNormals=NULL;
    stats.drawn++;stats.triangles+=m->nf;
    if(gpu)iso_gl_dynamic(m,points,x-camX,y,z-camZ,size,dir,flash && !prefs[FX]);
    else{
        IsoMesh posed=*m;posed.v=(IsoPoint *)points;
        iso_perspective(&image,&posed,x-camX,y,z-camZ,size,dir,0,flash && !prefs[FX]);
    }
}
static void dynamicMesh(int id,const IsoPoint *points,int x,int y,int z,int size,int dir,int flash){
    dynamicDetail(id,points,x,y,z,size,dir,flash,-1);
}
static IsoPoint socketWorld(const SkMatrix *m){
    int s=sx[poseTurn&15],c=sx[(poseTurn+4)&15],size=poseSize;
    return (IsoPoint){poseX+(m->t[0]*c+m->t[2]*s)*size/(1024*13),
        poseY+m->t[1]*size/1024,poseZ+(m->t[2]*c-m->t[0]*s)*size/(1024*13)};
}
// Menu previews and socket accessories are submitted synchronously.
static IsoPoint points[ISO_VERTEX_LIMIT];
static void accessory(int id,const SkMatrix *m,int size,int turn){
    IsoPoint origin=socketWorld(m);
    int s=sx[turn&15],c=sx[(turn+4)&15];
    for(unsigned i=0;i<model[id].nv;i++){
        IsoPoint v=model[id].v[i];
        int x=(v.x*c+v.z*s)/13,z=(v.z*c-v.x*s)/13;
        int a[3];
        for(int j=0;j<3;j++)a[j]=(m->r[j][0]*x+m->r[j][1]*v.y+m->r[j][2]*z+8192)>>14;
        points[i]=(IsoPoint){a[0],a[1],a[2]};
    }
    dynamicMesh(id,points,origin.x,origin.y,origin.z,size,poseTurn,0);
}

// 256 steps per revolution, Q14. Gameplay directions remain 16-way.
static int previewSine(unsigned a){
    static const int16_t quarter[65]={
        0,402,804,1205,1606,2006,2404,2801,3196,3590,3981,4370,
        4756,5139,5520,5897,6270,6639,7005,7366,7723,8076,8423,8765,
        9102,9434,9760,10080,10394,10702,11003,11297,11585,11866,12140,12406,
        12665,12916,13160,13395,13623,13842,14053,14256,14449,14635,14811,14978,
        15137,15286,15426,15557,15679,15791,15893,15986,16069,16143,16207,16261,
        16305,16340,16364,16379,16384
    };
    unsigned i=a&63;
    int v=quarter[(a&64)?64-i:i];
    return (a&128)?-v:v;
}
static int previewMesh(int id,int x,int y,int z,int packed){
    int size=packed>>8;
    if(perspectiveView||!modelPass||(unsigned)id>=modelCount||size<1||size>256||
       x< -4096||x>4096||z< -4096||z>4096||y< -512||y>512)return fault("preview parameters");
    IsoMesh m=model[id];
    int s=previewSine(packed),c=previewSine(packed+64);
    if(clipSet>=0 && rig.weights[id] && sk_sample(&rig,&actorPose,&m,id,clipSet,clipId,clipTime))
        m.v=actorPose.points;
    clipSet=-1;stride=flash=0;
    for(unsigned i=0;i<m.nv;i++){
        IsoPoint v=m.v[i];
        points[i]=(IsoPoint){(v.x*c+v.z*s+8192)>>14,v.y,(v.z*c-v.x*s+8192)>>14};
    }
    if(gpu)iso_gl_dynamic(model+id,points,x,y,z,size,0,0);
    else {m.v=points;iso_draw(&image,&m,x,y,z,size,0,0,0);}
    return 1;
}
