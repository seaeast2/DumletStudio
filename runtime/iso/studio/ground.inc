// Project a 16-unit cell map through the very same view as the models.
// Merge equal runs before submitting. Each material repeats every 128 units.
static void worldQuad(unsigned texture,int blend,int x,int z,int w,int h,
                      int u,int v,int du,int dv,int color,int alpha){
    IsoQuadVertex *q=quadSlot(texture,1,blend);
    quadRect(q,x-camX,z-camZ,w,h,u,v,du,dv,color,alpha);
    for(int k=0;k<4;k++){q[k].z=q[k].y;q[k].y=0;}
}
static void groundMaterials(const uint8_t *gain){
    static uint16_t toned[128*128];
    for(int i=0;i<4;i++){
        for(int j=0;j<128*128;j++){
            int c=tile[i][j/128][j%128];
            toned[j]=gain?lt_color(c,gain[0],gain[1],gain[2]):c;
        }
        if(!layers.terrain[i])layers.terrain[i]=iso_gl_texture(128,128,0,toned);
        else iso_gl_patch(layers.terrain[i],0,0,128,128,0,toned);
        layers.bytes+=sizeof toned;
    }
}
static void groundRects(void){
    enum { COLS=42,ROWS=30 };
    uint8_t cells[ROWS][COLS];
    int col0=(camX>>4)-21,row0=(camZ>>4)-20;
    for(int j=0;j<ROWS;j++){
        int z=row0+j;
        for(int i=0;i<COLS;i++){
            int x=col0+i;
            cells[j][i]=(unsigned)x<160&&(unsigned)z<96?land[z][x]:2;
        }
    }
    for(int k=0;k<4;k++)for(int j=0;j<ROWS;j++){
        for(int i=0;i<COLS;){
            if(cells[j][i]!=k){i++;continue;}
            int end=i+1,last=j+1;
            while(end<COLS&&cells[j][end]==k)end++;
            while(last<ROWS&&!memcmp(cells[j]+i,cells[last]+i,end-i)){
                memset(cells[last]+i,255,end-i);
                last++;
            }
            int x=(col0+i)*16,z=(row0+j)*16,w=(end-i)*16,h=(last-j)*16;
            int half=162-(z-camZ)*2/5;
            if(x+w>=camX-half&&x<=camX+half)
                worldQuad(layers.terrain[k],ISO_OPAQUE,x,z,w,h,(x&127)*512,(z&127)*512,w*512,h*512,WHITE,255);
            i=end;
        }
    }
    flushQuads();
}
// Use the CPU light grid, including wall occlusion. Power and pulse change
// vertex colors, so a stationary flickering lamp needs no texture updates.
static uint16_t maskCache[LT_MAX][32*32];
static uint16_t shadeCache[48][16*16];
static int shadeSlot;
static void groundLights(void){
    if(!layers.mask){
        layers.mask=iso_gl_texture(256,256,1,NULL);
        memset(maskCache,0,sizeof maskCache);
        memset(shadeCache,0,sizeof shadeCache);
    }
    shadeSlot=0;
    for(int i=0;i<lights.count;i++){
        int id=lights.list[i];
        const LtLamp *l=lights.lamp+id;
        if(l->x+128<camX-320||l->x-128>camX+320||l->z+128<camZ-320||l->z-128>camZ+144)continue;
        uint16_t pixels[1024];
        int u=(id%8)*32,v=(id/8)*32;
        for(int y=0;y<32;y++)for(int x=0;x<32;x++){
            int t=lt_weight(&lights,id,l->x-124+x*8,l->z-124+y*8);
            pixels[32*y+x]=0xfff0|((t*15+127)/255);
        }
        if(memcmp(maskCache[id],pixels,sizeof pixels)){
            memcpy(maskCache[id],pixels,sizeof pixels);
            iso_gl_patch(layers.mask,u,v,32,32,1,pixels);
            layers.bytes+=sizeof pixels;
        }
        int c=RGB(l->red,l->green,l->blue);
        worldQuad(layers.mask,ISO_ADD,l->x-128,l->z-128,256,256,u*256,v*256,8192,8192,c,clamp(l->power,0,255));
    }
    flushQuads();
}
static void residentGround(void){
    static uint32_t previousTone;
    chooseLights();
    const uint8_t *gain=level&&lightPath?level->sky.gain[16]:NULL;
    uint32_t tone=gain?1+gain[0]+256u*gain[1]+65536u*gain[2]:0;
    int refresh=groundTheme!=floorStyle;
    if(refresh){prepareGround();terrainPlan();}
    if(refresh||!layers.terrain[0]||tone!=previousTone){
        groundMaterials(gain);
        previousTone=tone;
    }
    iso_gl_perspective();
    groundRects();
    groundLights();
    layers.scene=1;
}
static void drawGround(void){
    if(layers.active)residentGround();
    else {ground();lightFloor();}
}
