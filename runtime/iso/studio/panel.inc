// Vertical, translucent world-space panel before the model pass. Use the same
// projected corners for ES quads and the RGB565 software scan converter.
static int worldPanel(int x,int z,int u,int v,unsigned style){
    int height=style>>24,alpha=(style>>16)&255,color=style&65535;
    if(!perspectiveView||modelPass||!height||x<0||u<0||x>WIDTH||u>WIDTH||
       z<0||v<0||z>LENGTH||v>LENGTH)return fault("panel geometry");
    if(!alpha)return 0;
    IsoPoint p[]={project(x,0,z),project(u,0,v),project(u,height,v),project(x,height,z)};
    int top=240,bottom=0,left=320,right=0;
    for(int i=0;i<4;i++){
        if(p[i].z==-32768)return 0;
        if(p[i].y<top)top=p[i].y;
        if(p[i].y>bottom)bottom=p[i].y;
        if(p[i].x<left)left=p[i].x;
        if(p[i].x>right)right=p[i].x;
    }
    if(top>=bottom||left>=right)return 0;
    if(layers.scene){
        IsoQuadVertex *q=quadSlot(layers.font,0,ISO_ALPHA);
        quadRect(q,0,0,1,1,256,SPRITE_Y*128,0,0,color,alpha);
        for(int i=0;i<4;i++){
            int j=i<2?i:5-i;
            q[i].x=p[j].x;q[i].y=p[j].y;
        }
        return 1;
    }
    int a=(alpha+4)>>3,b=32-a;
    unsigned rb=(color&0xf81f)*a,g=(color&0x7e0)*a;
    for(int row=top<0?0:top;row<bottom&&row<240;row++){
        int lo=320,hi=0;
        for(int i=0;i<4;i++){
            IsoPoint m=p[i],n=p[(i+1)&3];
            if((m.y>row)==(n.y>row))continue;
            int px=m.x+(int)((int64_t)(row-m.y)*(n.x-m.x)/(n.y-m.y));
            if(px<lo)lo=px;
            if(px>hi)hi=px;
        }
        for(int col=lo<0?0:lo;col<hi&&col<320;col++){
            unsigned old=image.rgb[row][col];
            image.rgb[row][col]=((((old&0xf81f)*b+rb)>>5)&0xf81f)|((((old&0x7e0)*b+g)>>5)&0x7e0);
        }
    }
    return 1;
}
