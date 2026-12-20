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
static void accessory(int id,const SkMatrix *m,int size,int turn){
    IsoPoint origin=socketWorld(m);
    IsoPoint points[1024];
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
