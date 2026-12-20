// Reconstruct the same floor point as terrain.h. Never paint on the HUD.
static int receivesShade(int x,int z){
    if((unsigned)x>=WIDTH||(unsigned)z>=LENGTH)return 0;
    EACH_MARKER(i){
        Marker *m=level->items+i;
        if(m->kind==LV_FLOOR&&containsPoint(m,x-siteX,z-siteZ)&&!m->receive)return 0;
    }
    return 1;
}
static void contactShade(int x,int z,int radius,int lift,const Marker *source){
    if(!level||!level->sky.receive||(source&&!source->cast)||lift>=36)return;
    int power=level->sky.opacity*(36-lift)/36;
    int cx=x-level->sky.dx*radius/180,cz=z-level->sky.dz*radius/180;
    int rr=radius*radius,clip=0,checkFloor=0;
    for(int i=0;i<lights.walls;i++){
        const LtWall *b=lights.wall+i;
        if(b->x<=cx+radius&&b->right>=cx-radius&&b->z<=cz+radius&&b->back>=cz-radius){clip=1;break;}
    }
    EACH_MARKER(i)if(level->items[i].kind==LV_FLOOR&&!level->items[i].receive)checkFloor=1;
    if(cx<radius||cz<radius||cx+radius>=WIDTH||cz+radius>=LENGTH)checkFloor=1;
    if(layers.scene){
        IsoPoint a=project(cx,0,cz-radius),b=project(cx,0,cz+radius),p=project(cx,0,cz);
        if(a.z==-32768||b.z==-32768||p.z==-32768||a.y>=219||b.y<20)return;
        int w=clamp(1600*radius/(1600-4*(cz-camZ)),1,96);
        if(p.x+w<0||p.x-w>=320)return;
        int height=b.y-a.y+1;
        int alpha=clamp(power*2,0,255);
        if((!checkFloor&&!clip)||shadeSlot>=48){
            sprite(p.x-w,a.y,w*2+1,height,64,SPRITE_Y,32,32,0,alpha);
            return;
        }
        // Only clipped shadows need their own small mask.
        int id=shadeSlot++,u=(id%16)*16,v=160+(id/16)*16;
        uint16_t mask[256];
        for(int j=0;j<16;j++)for(int i=0;i<16;i++){
            int dx=2*i-15,dz=2*j-15;
            int wx=cx+dx*radius/16,wz=cz+dz*radius/16;
            int k=256-dx*dx-dz*dz;
            if(k<0||(checkFloor&&!receivesShade(wx,wz))||(clip&&lt_blocked(&lights,x,z,1,wx,wz)))k=0;
            mask[j*16+i]=0xfff0|(k*15/256);
        }
        if(memcmp(mask,shadeCache[id],sizeof mask)){
            memcpy(shadeCache[id],mask,sizeof mask);
            iso_gl_patch(layers.mask,u,v,16,16,1,mask);
            layers.bytes+=sizeof mask;
        }
        quadRect(quadSlot(layers.mask,0,ISO_ALPHA),p.x-w,a.y,w*2+1,height,u*256,v*256,4096,4096,0,alpha);
        return;
    }
    int falloff=power*65536/rr;
    for(int v=20;v<219;v++){
        int wz=camZ+floorZ[v],dz=wz-cz;
        if(abs(dz)>=radius)continue;
        int step=floorStep[v],start=clamp(158+(cx-radius-camX)*4096/step,0,320);
        int end=clamp(162+(cx+radius-camX)*4096/step,0,320);
        for(int u=start;u<end;u++){
            int wx=camX+(((u-160)*step)>>12),w=rr-sq(wx-cx)-sq(dz);
            if(w<=0||(checkFloor&&!receivesShade(wx,wz))||(clip&&lt_blocked(&lights,x,z,1,wx,wz)))continue;
            int k=128-((falloff*w)>>16);
            image.rgb[v][u]=lt_color(image.rgb[v][u],k,k,k);
        }
    }
}
// A dodge cue at the collision plane. Keep it under actors and independent
// of sun direction, lighting quality and particle settings.
static void missileShadows(void){
    static const int halfWidth[]={5,4,2};
    for(int i=0;i<48;i++){
        const Missile *q=shot+i;
        if(!q->ttl)continue;
        IsoPoint p=project(q->x/4,0,q->z/4);
        if(p.x< -5||p.x>=325||p.y<18||p.y>=221)continue;
        if(layers.scene){
            sprite(p.x-5,p.y-2,11,5,32,SPRITE_Y,32,32,contrast?RGB(120,84,40):RGB(80,36,24),210);
            sprite(p.x-4,p.y-1,9,3,32,SPRITE_Y,32,32,0,195);
            continue;
        }
        for(int dy=-2;dy<=2;dy++){
            int y=p.y+dy,w=halfWidth[abs(dy)];
            if(y<20||y>=219)continue;
            for(int x=p.x-w;x<=p.x+w;x++){
                if((unsigned)x>=320)continue;
                uint16_t *pixel=&image.rgb[y][x];
                // Soft ember rim keeps the dark core legible on cave floors.
                if(abs(dy)==2||abs(x-p.x)==w)
                    *pixel=((*pixel&0xf7de)>>1)+(contrast?RGB(120,84,40):RGB(80,36,24));
                else *pixel=(*pixel&0xe79c)>>2;
            }
        }
    }
}
