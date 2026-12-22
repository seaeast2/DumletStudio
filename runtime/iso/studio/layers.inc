// Resident ES layers. All storage is bounded. Reuse the batch between passes.

enum { FONT_W=256,FONT_H=512,SPRITE_Y=480 };
typedef char FontFits[(95+384<=480)?1:-1];
static struct {
    unsigned font,sky,terrain[4],mask;
    unsigned texture,n,bytes,draws,frames,peak;
    int world,blend,scene,skyKey,active,meshPath;
    const char *comparison;
    IsoQuadVertex vertex[4*ISO_BATCH_QUADS];
} layers;

static void flushQuads(void){
    if(layers.n){
        QuadBatch batch={layers.texture,layers.vertex,layers.n,layers.world,layers.blend};
        if(!renderer_draw_quads(renderer,&batch))fault("layer batch");
        layers.n=0;layers.draws++;
    }
}
static IsoQuadVertex *quadSlot(unsigned texture,int world,int blend){
    if(layers.n==ISO_BATCH_QUADS || texture!=layers.texture || world!=layers.world || blend!=layers.blend)
        flushQuads();
    layers.texture=texture;layers.world=world;layers.blend=blend;
    return layers.vertex+4*layers.n++;
}
static void quadRect(IsoQuadVertex *q,int x,int y,int w,int h,int u,int v,int du,int dv,
                     int color,int alpha){
    int r=color>>11,g=(color>>5)&63,b=color&31;
    *q=(IsoQuadVertex){x,y,0,0,u,v,(r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2),alpha};
    q[1]=q[2]=q[3]=*q;
    q[1].x=q[3].x=x+w;q[2].y=q[3].y=y+h;
    q[1].u=q[3].u=u+du;q[2].v=q[3].v=v+dv;
}
static void makeFont(void){
    static uint16_t pixels[FONT_H][FONT_W];
    for(int k=0;k<95+(int)(fontCount);k++){
        for(int y=0;y<(k<95?11:12);y++){
            unsigned bits=k<95?glyph[k][y]:hangul[k-95][y+1];
            for(int x=0;x<(k<95?6:12);x++)
                if(bits&(1<<x))pixels[16*(k/16)+y][(k%16)*16+x]=0xffff;
        }
    }
    // Solid white, a hard disc, and a feathered disc share the last rows.
    for(int y=0;y<32;y++)for(int x=0;x<32;x++){
        int d=sq(2*x-31)+sq(2*y-31);
        pixels[SPRITE_Y+y][x]=0xffff;
        pixels[SPRITE_Y+y][x+32]=d<=1024?0xffff:0;
        pixels[SPRITE_Y+y][x+64]=0xfff0|clamp((1024-d)*15/1024,0,15);
    }
    layers.font=iso_gl_texture(FONT_W,FONT_H,1,&pixels[0][0]);
    layers.bytes+=sizeof pixels;
}
static void layerStart(void){
    if(!layers.active)return;
    layers.bytes=layers.draws=0;
    if(!layers.font)makeFont();
}
static void layerClose(void){
    iso_gl_release(layers.font);iso_gl_release(layers.sky);iso_gl_release(layers.mask);
    for(int i=0;i<4;i++)iso_gl_release(layers.terrain[i]);
    memset(&layers,0,sizeof layers);
}
static void sprite(int x,int y,int w,int h,int u,int v,int sw,int sh,int c,int alpha){
    if(w<=0||h<=0||x>=320||y>=240||x+w<=0||y+h<=0)return;
    quadRect(quadSlot(layers.font,0,ISO_ALPHA),x,y,w,h,u*256,v*128,sw*256,sh*128,c,alpha);
}
static void glyphSprite(int k,int x,int y,int size,int c){
    int w=k<95?6:12,h=k<95?11:12;
    if(k==0)return;
    sprite(x,y,w*size,h*size,(k%16)*16,(k/16)*16,w,h,c,255);
}
static void segment(int x,int y,int a,int b,int color){
    if((x<0&&a<0)||(x>=320&&a>=320)||(y<0&&b<0)||(y>=240&&b>=240))return;
    int dx=a-x,dy=b-y;
    int vertical=abs(dy)>abs(dx);
    if(vertical?dy<0:dx<0){int t=x;x=a;a=t;t=y;y=b;b=t;}
    IsoQuadVertex *q=quadSlot(layers.font,0,ISO_ALPHA);
    quadRect(q,x,y,1,1,256,SPRITE_Y*128,0,0,color,255);
    if(vertical){q[2].x=a;q[3].x=a+1;q[2].y=q[3].y=b+1;}
    else {q[1].y=b;q[3].y=b+1;q[1].x=q[3].x=a+1;}
}
// Cache only the non-moving part of each menu background.
static int cachedBackdrop(int key){
    if(!layers.active)return 0;
    if(layers.skyKey!=key)return 0;
    return 1;
}
static void showBackdrop(int key){
    if(!layers.active)return;
    if(layers.skyKey!=key){
        if(!layers.sky)layers.sky=iso_gl_texture(512,256,0,NULL);
        iso_gl_patch(layers.sky,0,0,320,240,0,&image.rgb[0][0]);
        layers.bytes+=sizeof image.rgb;
        layers.skyKey=key;
    }
    quadRect(quadSlot(layers.sky,0,ISO_OPAQUE),0,0,320,240,0,0,40960,61440,0xffff,255);
    layers.scene=1;
}
static void finishLayers(void){
    if(!layers.active)return;
    flushQuads();
    layers.frames++;
    if(layers.bytes>layers.peak)layers.peak=layers.bytes;
    layers.scene=0;
}
static int backdropKey;
static int restoreBackdrop(int key){
    if(layers.active){
        if(cachedBackdrop(key)){showBackdrop(key);return 1;}
        layers.scene=0;
    }else if(backdropKey==key){
        memcpy(image.rgb,back.rgb,sizeof image.rgb);
        return 1;
    }
    return 0;
}
static void saveBackdrop(int key){
    if(layers.active)showBackdrop(key);
    else {memcpy(back.rgb,image.rgb,sizeof image.rgb);backdropKey=key;}
}
