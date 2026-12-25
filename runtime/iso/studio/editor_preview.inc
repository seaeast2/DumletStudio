// PC-only DVP1. Capture the first playable frame of the real VM in an isolated
// build directory. Floor rectangles remain editable in Godot, so export the
// underlying unpainted-by-markers grid separately from the four materials.
static void previewPixel(FILE *f,int c){
    fputc((c>>11)*255/31,f);
    fputc(((c>>5)&63)*255/63,f);
    fputc((c&31)*255/31,f);
}
static void previewPlacement(FILE *f,Placement p){
    const IsoMesh *mesh=lightMesh(shape(p.id),p.id<MODEL_COUNT?p.id:-1,p.x,p.y+p.size/2,p.z,p.turn);
    int s=sx[p.turn&15],c=sx[(p.turn+4)&15];
    for(unsigned i=0;i<mesh->nf;i++){
        IsoFace t=mesh->f[i];
        unsigned ids[]={t.a,t.b,t.c};
        for(int j=0;j<3;j++){
            IsoPoint v=mesh->v[ids[j]];
            float xyz[]={(p.x-siteX+(v.x*c+v.z*s)*p.size/16384.f)/16.f,
                         (p.y+v.y*p.size/128.f)/16.f,
                         (p.z-siteZ+(v.z*c-v.x*s)*p.size/16384.f)/16.f};
            fwrite(xyz,sizeof xyz,1,f);
        }
        fwrite(&t.color,2,1,f);
    }
}
static int exportViewport(void){
    if(!level||level->info.id!=previewID)return fault("editor stage mismatch");
    FILE *f=fopen("viewport.bin","wb");
    if(!f)return fault("editor preview open");
    fwrite("DVP1",4,1,f);
    int header[]={previewID,camX-siteX,camZ-siteZ};
    fwrite(header,sizeof header,1,f);
    for(int y=0;y<240;y++)for(int x=0;x<320;x++)previewPixel(f,image.rgb[y][x]);
    for(int j=0;j<48;j++)for(int i=0;i<48;i++){
        int col=(siteX>>4)-24+i,row=(siteZ>>4)-24+j;
        fputc((unsigned)col<160&&(unsigned)row<96?baseTerrainType(row,col,groundTheme):2,f);
    }
    const uint8_t *gain=level->sky.gain[16];
    for(int k=0;k<4;k++)for(int z=0;z<128;z++)for(int x=0;x<128;x++){
#ifdef STUDIO_GAME_MODULE
        int c=tile[k][z][x];
#else
        int c=0;
#endif
        previewPixel(f,lightPath?lt_color(c,gain[0],gain[1],gain[2]):c);
    }
    for(int j=0;j<96;j++)for(int i=0;i<96;i++){
        int c=0;
        for(int n=0;n<lights.count;n++){
            int id=lights.list[n];
            LtLamp *l=lights.lamp+id;
            int w=lt_weight(&lights,id,siteX-380+i*8,siteZ-380+j*8);
            c=lt_add(c,l,w*l->power/255);
        }
        previewPixel(f,c);
    }
    detailNormals=NULL;
    for(int cell=0;cell<15;cell++)for(int j=0;j<used[cell];j++){
        Placement p=decor[cell][j];
        if(abs(p.x-siteX)<384 && abs(p.z-siteZ)<384)previewPlacement(f,p);
    }
    for(int i=0;i<groupCount;i++)if((previewGroup&(1u<<i)) &&
        abs(group[i].x-siteX)<384&&abs(group[i].z-siteZ)<384)previewPlacement(f,group[i]);
    int ok=!ferror(f);
    if(fclose(f)||!ok)return fault("editor preview write");
    return 0;
}
