// World ground sampled along rays. At y=0 each screen row has a constant
// depth. Cache the inverse projection and texture coordinates, not a world bitmap.
static uint16_t tile[4][128][128];
static int floorZ[240],floorStep[240];
static int groundTheme=-1;
static uint32_t noise(unsigned a){
    a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;return a^(a>>16);
}
static int tint(int r,int g,int b,int add){
    return RGB(clamp(r+add,0,255),clamp(g+add,0,255),clamp(b+add,0,255));
}
// Authored terrain uses 16-unit cells. Unpainted cells keep the generated floor.
static unsigned char painted[96][160];
typedef struct {int pattern,base,edge,grain;} Material;
static Material materials[4];
static void clearTerrain(void){
    memset(painted,0,sizeof painted);
    memset(materials,0,sizeof materials);
}
static int paintTerrain(int x,int z,int w,int h,int k){
    if((unsigned)k>=4||x<0||z<0||w<1||h<1||w>160||h>96||x>160-w||z>96-h)
        return fault("terrain rectangle");
    for(int j=z;j<z+h;j++)memset(painted[j]+x,k+1,w);
    groundTheme=-1;
    return 0;
}
static int setMaterial(int k,int pattern,int base,int edge,int grain){
    if((unsigned)k>=4||(unsigned)pattern>6||(unsigned)base>0xffffff||
       (unsigned)edge>0xffffff||(unsigned)grain>31)return fault("terrain material");
    materials[k]=(Material){pattern,base,edge,grain};
    groundTheme=-1;
    return 0;
}
static int materialPixel(Material m,int x,int z,unsigned hash){
    int u=x,v=z,accent=0,light=0;
    int a=(int)(noise((x>>3)+16*(z>>3))&15)-8;
    int wave=(sx[x>>3]+sx[((z>>3)+3)&15])/4;
    switch(m.pattern){
    case 1: // Staggered planks, grain and pairs of nails.
        u=(x+((z>>3)&1)*32)&63;v=z&7;
        accent=!v||!u;
        light=(int)(noise((z>>3)*128+(x>>5))&15)-8+(v==1?12:0);
        if((u==3||u==61)&&(v==2||v==6))light=32;
        break;
    case 2: // Mottled earth / foliage
        light=a+(int)(noise((x>>2)+32*(z>>2))&7)-4;
        accent=(hash&31)<2 || (a>4 && (hash&15)<4);
        break;
    case 3: // Ripples
        v=(z+wave)&15;
        light=a/2+v-8;
        accent=v==0 && (noise((x>>4)+8*(z>>4))&3)!=0;
        break;
    case 4: // Veined rock
        u=(x+z+wave+(int)(hash&1))&31;
        v=(x-z+sx[(x>>3)&15]/3)&63;
        accent=u<2||v<2;
        light=a+((u<5||u>28||v<5||v>60)?20:0);
        break;
    case 5: // Diagonal cut stone
        u=(x+z)&31;v=(x-z)&31;
        accent=u<2||v<2;
        light=a/2+(u==2||v==2?12:0);
        break;
    case 6: // Clouds
        light=(sx[(x>>3)&15]+sx[(z>>3)&15])/2+a/2;
        accent=light>8;
        break;
    }
    int rgb=accent?m.edge:m.base;
    return tint(rgb>>16,(rgb>>8)&255,rgb&255,light+((int)(hash&31)-16)*m.grain/16);
}
static void prepareGround(void){
    const int *p=floorRGB;
    groundTheme=floorStyle;
    for(int i=0;i<240;i++){
        floorZ[i]=400*(i-120)/(i+120);
        floorStep[i]=240*4096/(i+120);
    }
    for(int z=0;z<128;z++)for(int x=0;x<128;x++){
        int a=(x+z)&127,b=(x-z)&127;
        if(groundTheme==1 || groundTheme==3){
            a=x^((z&32)?16:0);b=z;
        }
        if(groundTheme==2){a=x+((z&16)?16:0);b=z*2;}
        unsigned h=noise(x+128*z);
        int grain=(h&7)-4;
        int edge=(a&31)<2 || (b&31)<2;
        if(groundTheme==4 && ((a&63)<2 || (b&63)<2))grain+=23;
        int v=((noise((a>>5)+4*(b>>5))>>6)&15)-8;
        int bevel=edge?-19:(a&31)==2 || (b&31)==2?13:0;
        tile[0][z][x]=tint(p[0]+7,p[1]+8,p[2]+8,v+bevel+grain);
        int patch=(noise((x>>3)+(z>>3)*16)&15)-10;
        v=(noise((a>>4)+(b>>4)*8)&15)-8;
        tile[1][z][x]=tint(p[0]/2,p[1]*3/4,p[2]*2/3,patch+v+grain+((h&127)==0?24:0));
        int light=((z+(sx[x>>3]>>2))&15)==0?19:0;
        tile[2][z][x]=tint(9,26,53,light+v/2+grain/2);
        int px=x+((z&16)?16:0);
        int joint=!(z&15)||!(px&31);
        v=(noise(((px>>5)&3)+(z>>4)*4)&15)-6;
        tile[3][z][x]=tint(p[0]+20,p[1]+12,p[2],grain+v+(joint?-20:0));
        for(int i=0;i<4;i++)if(materials[i].pattern)
            tile[i][z][x]=materialPixel(materials[i],x,z,h);
    }
}
static unsigned char land[96][160];
static int baseTerrainType(int row,int col,int theme){
        int x=col*16+8,z=row*16+8;
        int u=abs((x&511)-256),v=abs((z&511)-256);
        int k=1;
        if(u<37 || v<37)k=3;
        int style=((x>>9)+(z>>9)*5+theme)%4;
        if((style==0 && u+v<200) || (style==1 && u<152 && v<120) ||
           (style==2 && u*u+v*v<150*150) ||
           (style==3 && u<152 && v<136 && (u<96 || v<80)))k=0;
        if(theme==0 && u>144 && v>144 && (u>208 || v>208))k=2;
        if(col==0||row==0||row==95||col==159)k=2;
        if(painted[row][col])k=painted[row][col]-1;
        return k;
}
static int terrainType(int row,int col,int theme){
        int k=baseTerrainType(row,col,theme);
        int x=col*16+8,z=row*16+8;
        if((x>>9)==(siteX>>9) && (z>>9)==(siteZ>>9)){
            EACH_MARKER(i){
                Marker *m=level->items+i;
                if(m->kind==LV_FLOOR && containsPoint(m,x-siteX,z-siteZ))k=m->a;
            }
        }
        return k;
}
static void terrainPlan(void){
    for(int row=0;row<96;row++)for(int col=0;col<160;col++){
        land[row][col]=terrainType(row,col,groundTheme);
    }
}
static void chooseLights(void);
static int staticChanged(void);
static void floorSpans(IsoCanvas *canvas,int dynamic);
static void ground(void){
    chooseLights();
    static int oldX=-1,oldZ=-1;
    static uint32_t oldTone;
    const uint8_t *gain=level&&lightPath?level->sky.gain[16]:NULL;
    uint32_t tone=gain?1+gain[0]+256u*gain[1]+65536u*gain[2]:0;
    if(staticChanged())oldX=-1;
    if(oldTone!=tone){oldTone=tone;oldX=-1;}
    if(groundTheme!=floorStyle){prepareGround();terrainPlan();oldX=-1;}
    if(camX!=oldX || camZ!=oldZ){
        oldX=camX;oldZ=camZ;
        for(int y=20;y<219;y++){
            int z=camZ+floorZ[y],step=floorStep[y];
            int u=camX*4096-160*step;
            const unsigned char *map=(unsigned)z<LENGTH?land[z>>4]:NULL;
            const uint16_t *textures[4];
            for(int k=0;k<4;k++)textures[k]=tile[k][z&127];
            uint16_t *row=back.rgb[y];
            // Sample material once per 16-world-unit span.
            int col=0;
            while(col<320){
                int cell=u>>16;
                int k=map && (unsigned)cell<160?map[cell]:2;
                const uint16_t *strip=textures[k];
                int end=(cell+1)*65536;
                do{row[col++]=strip[(u>>12)&127];u+=step;}while(u<end && col<320);
            }
        }
        if(gain){
            uint16_t rg[2048],blue[32];
            for(int i=0;i<2048;i++)rg[i]=lt_color(i<<5,gain[0],gain[1],0);
            for(int i=0;i<32;i++)blue[i]=lt_color(i,0,0,gain[2]);
            for(int v=20;v<219;v++)for(int u=0;u<320;u++){
                int c=back.rgb[v][u];back.rgb[v][u]=rg[c>>5]|blue[c&31];
            }
        }
        floorSpans(&back,0);
    }
    memcpy(image.rgb,back.rgb,sizeof image.rgb);
    if(!gpu)memset(image.z,0x80,sizeof image.z);
}
static IsoPoint project(int x,int y,int z){
    IsoPoint p;
    iso_project(x-camX,y,z-camZ,&p);
    return p;
}
static void fieldLine(int x,int z,int xx,int zz,int c){
    IsoPoint a=project(x,0,z),b=project(xx,0,zz);
    if(a.z!=-32768 && b.z!=-32768)line(a.x,a.y,b.x,b.y,c);
}
static void fieldRing(int x,int z,int r,int c){
    if(abs(z-camZ)>400+r || abs(x-camX)>320+r)return;
    IsoPoint a=project(x,0,z+r);
    for(int i=1;i<=16;i++){
        IsoPoint b=project(x+sx[i&15]*r/13,0,z+sx[(i+4)&15]*r/13);
        if(a.z!=-32768 && b.z!=-32768)line(a.x,a.y,b.x,b.y,c);
        a=b;
    }
}
