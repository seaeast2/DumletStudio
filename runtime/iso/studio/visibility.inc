// Local geometry is relative to the camera focus. All projections share
// d=1600-4*z-3*y, sx=160+1600*x/d, sy=120+320*(3*z-4*y)/d.
enum { WALL=MODEL_COUNT, PINE, ROCK, MAX_SHAPES };
static IsoPoint blockV[]={
    {-104,0,-24},{104,0,-24},{104,0,24},{-104,0,24},
    {-104,128,-24},{104,128,-24},{104,128,24},{-104,128,24}};
#define FACE(a,b,c,d,t) {a,b,c,t},{a,c,d,t}
static IsoFace blockF[]={
    FACE(0,1,5,4,0x18e5),FACE(1,2,6,5,0x2949),FACE(2,3,7,6,0x422b),
    FACE(3,0,4,7,0x31ed),FACE(4,5,6,7,0x8494)};
static IsoPoint pineV[]={
    {-9,0,-8},{9,0,-8},{9,0,8},{-9,0,8},{0,100,0},
    {-53,27,-36},{43,26,-47},{51,28,32},{-43,30,44},{1,99,-2},
    {-34,62,-26},{23,57,-31},{32,62,28},{-32,56,26},{-2,128,0}};
static IsoFace pineF[]={
    {0,1,4,0x51c5},{1,2,4,0x4145},{2,3,4,0x6286},{3,0,4,0x51a5},
    {5,6,9,0x1928},{6,7,9,0x1168},{7,8,9,0x22ca},{8,5,9,0x2b0c},
    {10,11,14,0x11a9},{11,12,14,0x1a4b},{12,13,14,0x2b6c},{13,10,14,0x446f}};
static IsoPoint stoneV[]={{-90,0,-65},{50,0,-84},{114,0,22},{-57,0,104},{-36,102,-41},{44,78,36}};
static IsoFace stoneF[]={{0,1,4,0x2969},{1,5,4,0x5acd},{1,2,5,0x2968},{2,3,5,0x31cc},
                         {3,4,5,0x632f},{3,0,4,0x42ad}};
#undef FACE
#define SHAPE(v,f) {sizeof(v)/sizeof(v[0]),sizeof(f)/sizeof(f[0]),v,f}
static IsoMesh scenery[]={SHAPE(blockV,blockF),SHAPE(pineV,pineF),SHAPE(stoneV,stoneF)};
static const IsoMesh *shape(int id){return id<WALL?model+id:scenery+id-WALL;}
typedef struct {int r,lo,hi;} Bound;
typedef struct {int x0,x1,y0,y1,depth;} Cover;
typedef struct {int total,grid,frustum,hidden,drawn,triangles;} Counts;
static Bound bounds[MAX_SHAPES];
static Cover cover[15];
static int ncover,disableCull;
static Counts stats;
enum { SLOTS=112 };
static Placement decor[15][SLOTS];
static int used[15];
#include "detail.inc"
static void prop(int cell,int id,int x,int y,int z,int size,int turn){
    if(used[cell]>=SLOTS){fault("decor capacity");return;}
    decor[cell][used[cell]++]=(Placement){id,x,y,z,size,turn};
}
static void prepareBounds(void){
    detailReset();
    for(int id=0;id<MAX_SHAPES;id++){
        const IsoMesh *m=shape(id);
        Bound b={0,0,0};
        for(int i=0;i<(int)m->nv;i++){
            IsoPoint v=m->v[i];
            int r=abs(v.x)+abs(v.z);
            if(r>b.r)b.r=r;
            if(v.y<b.lo)b.lo=v.y;
            if(v.y>b.hi)b.hi=v.y;
        }
        bounds[id]=b;
    }
}
// The front plane of a solid wall bounds an inscribed screen rectangle.
// Never reject intersecting depth ranges or geometry straddling the near plane.
static void occluder(int x,int z){
    IsoPoint a=project(x-52,64,z+12),b=project(x+52,64,z+12);
    IsoPoint c=project(x-52,0,z+12),d=project(x+52,0,z+12);
    if(a.z==-32768 || c.z==-32768 || ncover>=15)return;
    cover[ncover++]=(Cover){(a.x>c.x?a.x:c.x)+3,(b.x<d.x?b.x:d.x)-3,
        a.y+3,c.y-3,c.z-3};
}
static int visible(int x,int y,int z,int r,int top,int cullHidden){
    if(disableCull)return 1;
    int depth=4*z+3*y,nearD=1600-depth-4*r-3*top,farD=1600-depth+4*r;
    int lower=3*(z-r)-4*(y+top),upper=3*(z+r)-4*y;
    if(nearD>3200 || farD<200 || 10*(abs(x)-r)>farD+16 ||
       8*lower>3*farD+32 || 8*upper< -3*farD-32){
        stats.frustum++;return 0;
    }
    if(cullHidden && nearD>=200){
        for(int i=0;i<ncover;i++){
            Cover o=cover[i];
            if(1600-nearD>=o.depth)continue;
            // All four inequalities must hold even at the worst corner.
            int l=o.x0-160,h=o.x1-160,t=o.y0-120,b=o.y1-120;
            if(1600*(x-r)>l*(l>0?farD:nearD) && 1600*(x+r)<h*(h<0?farD:nearD) &&
               320*lower>t*(t>0?farD:nearD) && 320*upper<b*(b<0?farD:nearD)){
                stats.hidden++;return 0;
            }
        }
    }
    return 1;
}
static void submit(int id,int x,int y,int z,int size,int dir,int stride,int flash,uint8_t *tier,const Marker *marker){
    const IsoMesh *m=detailModel(id,y,z,size,tier,marker,2);
    int transient=detailNormals!=NULL;
    stats.drawn++;stats.triangles+=m->nf;
    // Skin only visible, rigged NPCs. Keep the marker's LOD and light normals.
    int idle=marker && marker->kind==LV_NPC && id<modelCount && rig.weights[id] &&
        sk_sample(&rig,&actorPose,model+id,id,0,SK_IDLE,(tick&0xffff)+(x&15));
    animated=idle;
    m=lightMesh(m,id<MODEL_COUNT?id:-1,x,y+size/2,z,dir);
    animated=0;
    detailNormals=NULL;
    if(idle){
        if(gpu)iso_gl_dynamic(m,actorPose.points,x-camX,y,z-camZ,size,dir,0);
        else{
            IsoMesh posed=*m;posed.v=actorPose.points;
            iso_perspective(&image,&posed,x-camX,y,z-camZ,size,dir,0,0);
        }
    }else if(gpu&&(transient||m==&litCopy))iso_gl_transient(m,x-camX,y,z-camZ,size,dir,stride,flash && !prefs[FX]);
    else if(gpu)iso_gl_mesh(m,x-camX,y,z-camZ,size,dir,stride,flash && !prefs[FX]);
    else iso_perspective(&image,m,x-camX,y,z-camZ,size,dir,stride,flash && !prefs[FX]);
}
static int fieldDetail(int id,int x,int y,int z,int size,int dir,int stride,int flash,uint8_t *tier,const Marker *marker){
    Bound b=bounds[id];
    int r=((b.r+abs(stride))*size+127)/128+2;
    int lo=(b.lo*size>>7)-1,hi=(b.hi*size>>7)+2;
    stats.total++;
    if(!visible(x-camX,y+lo,z-camZ,r,hi-lo,id!=WALL))return 0;
    submit(id,x,y,z,size,dir,stride,flash && !prefs[FX],tier,marker);
    return 1;
}
static int fieldMesh(int id,int x,int y,int z,int size,int dir,int stride,int flash){
    return fieldDetail(id,x,y,z,size,dir,stride,flash,NULL,NULL);
}
// Hide foreground scenery along the camera ray to the player. Extend the
// old narrow-post test to wide silhouettes, including authored scenery.
static int obscuresPlayer(int id,int x,int y,int z,int size){
    if(size<36)return 0;
    int radius=clamp(bounds[id].r*size/192,32,110);
    int dz=z-heroZ;
    return abs(x-heroX)<radius && dz>=32-radius && dz<y+size*4/3+radius;
}
static void sceneryPass(void){
    detailFrame();

    ncover=0;stats=(Counts){0};
    int nearCells[15],count=0;
    for(int i=0;i<15;i++){
        if(!used[i])continue;
        Placement wall=decor[i][0];
        // Reject whole cells before testing models. Includes neighboring cells
        // and oversized editor props that extend beyond the authored square.
        int dx=abs((i%5)*512+256-camX),dz=(i/5)*512+256-camZ;
        if(!disableCull && (dx>740 || dz< -812 || dz>705)){
            stats.total+=used[i];stats.grid+=used[i];continue;
        }
        nearCells[count++]=i;
        int height=abs(wall.x-heroX)<73 && wall.z>=heroZ && wall.z-heroZ<112;
        if(wall.id==WALL && !height){
            if(fieldMesh(WALL,wall.x,0,wall.z,64,0,0,0))occluder(wall.x,wall.z);
        }
    }
    for(int k=0;k<count;k++){
        int i=nearCells[k];
        for(int j=decor[i][0].id==WALL;j<used[i];j++){
            Placement m=decor[i][j];
            if(obscuresPlayer(m.id,m.x,m.y,m.z,m.size))continue;
            fieldDetail(m.id,m.x,m.y,m.z,m.size,m.turn,0,0,&decorTier[i][j],NULL);
        }
    }
}
