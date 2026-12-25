static LtScene lights;
static IsoFace litFaces[ISO_FACE_LIMIT];
static IsoMesh litCopy;
static unsigned char oriented[16][27];
static LtLamp cachedStatic[LT_MAX];
static int staticDirty;
static unsigned lightBytes(void){
    return 4160+sizeof cachedStatic+sizeof staticDirty+sizeof lights+sizeof litFaces+sizeof litCopy+sizeof oriented+
        sizeof faceNormals+sizeof normalCount+sizeof normalOffset+sizeof(Sky)*256+2*sizeof(records)/sizeof(Marker);
}
static void setupLighting(void){
    const char *modeName=getenv("STUDIO_LIGHT");
    if(modeName&&!strcmp(modeName,"off"))lightPath=LIGHT_OFF;
    if(modeName&&!strcmp(modeName,"static"))lightPath=LIGHT_STATIC;
    lightPreview=getenv("STUDIO_LIGHT_PREVIEW")!=NULL;
    contrast=getenv("STUDIO_CONTRAST")!=NULL||access("contrast.flag",F_OK)==0;
    for(int d=0;d<16;d++)for(int n=0;n<27;n++){
        int x=n%3-1,z=n/9-1,y=n/3%3-1;
        int a=x*sx[(d+4)&15]+z*sx[d],b=z*sx[(d+4)&15]-x*sx[d];
        oriented[d][n]=13+((a>6)-(a< -6))+3*y+9*((b>6)-(b< -6));
    }
}
static void lightWalls(void){
    LtWall next[LT_WALLS];
    int count=0;
    for(int i=0;i<PH_STATIC;i++){
        if(!(physics.active[0]&(UINT64_C(1)<<i)))continue;
        const PhBody *b=physics.body+i;
        if(b->kind!=PH_SOLID||(i<32&&level&&i<level->info.count&&!level->items[i].cast))continue;
        next[count++]=(LtWall){b->x,b->z,b->right,b->back,b->bottom,b->top};
    }
    if(count!=lights.walls||memcmp(next,lights.wall,count*sizeof *next)){
        staticDirty=1;
        memcpy(lights.wall,next,count*sizeof *next);lights.walls=count;
        for(int i=0;i<LT_MAX;i++)lights.patch[i].r=0;
    }
}
static void chooseLights(void){
    LtScene *s=&lights;
    s->count=s->dynamic=s->baked=0;
    if(!level||!lightPath){s->previous=0;return;}
    lightWalls();
    int score[LT_MAX]={0};
    uint64_t chosen=0;
    for(int i=0;i<=32;i++){
        LtLamp *l=s->lamp+i;
        if(i==32){
            if(!dynamicLamp.power||prefs[FX])continue;
            *l=dynamicLamp;
        }else{
            if(i>=level->info.count)continue;
            Marker *m=level->items+i;
            if(watch[i].light){
                int blue=watch[i].color;
                *l=(LtLamp){siteX+m->x,18,siteZ+m->z,72,blue?60:255,190,blue?255:48,watch[i].light*16,0,1};
            }else{
            if(m->kind!=LV_POINT_LIGHT && !(m->kind==LV_EMITTER&&m->b==1))continue;
            const uint8_t *p=(const uint8_t*)m->text+52;
            *l=(LtLamp){siteX+m->x,m->a,siteZ+m->z,p[0],p[1],p[2],p[3],p[4],p[5],p[6]};
            }
        }
        if(!l->power||!l->r||abs(l->x-camX)>320+l->r||abs(l->z-camZ)>340+l->r)continue;
        if(!l->dynamic){s->list[s->count++]=i;continue;}
        if(lightPath!=LIGHT_FULL)continue;
        int distance=abs(l->x-camX)+abs(l->z-camZ);
        int weight=l->power*l->r/(32+distance);
        score[i]=1+weight+((s->previous>>i)&1)*(weight/8+1);
    }
    for(int k=0;k<(lightMode?1:4);k++){
        int best=-1;
        for(int i=0;i<LT_MAX;i++)if(score[i]&&(best<0||score[i]>score[best]))best=i;
        if(best<0)break;
        score[best]=0;chosen|=UINT64_C(1)<<best;
        s->list[s->count++]=best;s->dynamic++;
        LtLamp *l=s->lamp+best;
        if(!prefs[FX])l->power=clamp(l->power+l->pulse*sx[(tick+best*5)&15]/13,0,255);
    }
    s->previous=chosen;
    for(int j=0;j<s->count;j++)lt_bake(s,s->list[j]);
}
static int staticChanged(void){
    LtLamp current[LT_MAX]={0};
    for(int k=0;k<lights.count-lights.dynamic;k++){
        int id=lights.list[k];
        current[id]=lights.lamp[id];
    }
    if(!staticDirty&&!memcmp(current,cachedStatic,sizeof current))return 0;
    staticDirty=0;
    memcpy(cachedStatic,current,sizeof current);
    return 1;
}
#ifdef STUDIO_GAME_MODULE
static void floorSpans(IsoCanvas *canvas,int dynamic){
    int split=lights.count-lights.dynamic;
    int first=dynamic?split:0,last=dynamic?lights.count:split;
    if(first==last)return;
    for(int v=20;v<219;v++){
        uint16_t *row=canvas->rgb[v];
        int z=camZ+floorZ[v],step=floorStep[v];
        for(int k=first;k<last;k++){
            int id=lights.list[k];
            const LtLamp *l=lights.lamp+id;
            if(abs(z-l->z)>=l->r)continue;
            int left=clamp(158+(l->x-l->r-camX)*4096/step,0,320);
            int right=clamp(162+(l->x+l->r-camX)*4096/step,0,320);
            int x=camX*4096+(left-160)*step;
            lt_span(&lights,id,row,left,right,x,step,z);
        }
    }
}
static void lightFloor(void){floorSpans(&image,1);}
#endif
static const uint8_t *detailNormals;
static const IsoMesh *lightMesh(const IsoMesh *src,int id,int x,int y,int z,int dir){
    if(!level||!lightPath||src->nf>ISO_FACE_LIMIT||(src->uv&&src->tex))return src;
    int r=0,g=0,b=0;
    for(int j=0;j<lights.count;j++){
        LtLamp *l=lights.lamp+lights.list[j];
        int den=l->r*l->r;
        int a=den-sq(x-l->x)-sq(z-l->z)-sq(y-l->y);
        if(a<=0||lt_blocked(&lights,l->x,l->z,l->y,x,z))continue;
        int power=l->power*a/den;
        r+=power*l->red>>8;g+=power*l->green>>8;b+=power*l->blue>>8;
    }
    // Keep character silhouettes readable in deep ambient shade.
    int actor=animated;
    const uint8_t *normal=detailNormals?detailNormals:(unsigned)id<ISO_MODEL_LIMIT&&normalCount[id]==src->nf?faceNormals+normalOffset[id]:NULL;
    litCopy=*src;litCopy.f=litFaces;
    for(unsigned i=0;i<src->nf;i++){
        IsoFace f=src->f[i];
        int n=normal?oriented[dir&15][normal[i]]:13;
        const uint8_t *m=level->sky.gain[n];
        if(actor)f.color=lt_color(f.color,(m[0]+128)/2+r,(m[1]+128)/2+g,(m[2]+128)/2+b);
        else f.color=lt_color(f.color,m[0]+r,m[1]+g,m[2]+b);
        litFaces[i]=f;
    }
    return &litCopy;
}
