#define RGB(r,g,b) (((r)>>3)*2048+((g)>>2)*32+((b)>>3))
#define GOLD RGB(255,196,92)
#define WHITE RGB(255,245,219)
#define INK RGB(10,13,29)
#define RED RGB(250,74,79)
#define TEAL RGB(82,240,219)
#define Y(z) ((z)*5/8)
static void box(int x,int y,int w,int h,int c){
    if(layers.scene){sprite(x,y,w,h,1,SPRITE_Y,1,1,c,255);return;}
    int end=clamp(x+w,0,320),bot=clamp(y+h,0,240);
    for(int j=y<0?0:y;j<bot;j++)
        for(int i=x<0?0:x;i<end;i++)image.rgb[j][i]=c;
}
static void line(int x,int y,int a,int b,int c){
    if(layers.scene){segment(x,y,a,b,c);return;}
    int n=abs(a-x)>abs(b-y)?abs(a-x):abs(b-y);
    if(!n)return;
    int u=x*256,v=y*256,du=(a-x)*256/n,dv=(b-y)*256/n;
    for(int i=0;i<=n;i++,u+=du,v+=dv)
        if((unsigned)u<320*256 && (unsigned)v<240*256)image.rgb[v>>8][u>>8]=c;
}
static void oval(int x,int y,int w,int h,int c){
    if(layers.scene){sprite(x-w,y-h,2*w+1,2*h+1,32,SPRITE_Y,32,32,c,255);return;}
    int k=w;
    for(int j=0;j<=h;j++){
        while(k>0 && k*k*h*h+j*j*w*w>w*w*h*h)k--;
        box(x-k,y+j,2*k+1,1,c);box(x-k,y-j,2*k+1,1,c);
    }
}
static void circle(int x,int z,int r,int c){
    for(int i=0;i<16;i++)
        line(x+sx[i]*r/13,Y(z+sx[(i+4)&15]*r/13),x+sx[(i+1)&15]*r/13,Y(z+sx[(i+5)&15]*r/13),c);
}
static const char *tr(const char *msg){
    if(!prefs[LANGUAGE] || (unsigned char)*msg>=128)return msg;
    int lo=0,hi=messageCount;
    while(lo<hi){
        int m=(lo+hi)/2;
        int result=strcmp(msg,messages[m].key);
        if(!result)return messages[m].value;
        if(result<0)hi=m;else lo=m+1;
    }
    return msg;
}
static int measure(const char *s){
    int width=0;
    for(;*s;s++){
        unsigned c=(unsigned char)*s;
        if(c<128)width+=6;
        else if(c>=224)width+=12;
    }
    return width;
}
static int letterIndex(unsigned code){
    int lo=0,hi=fontCount;
    while(lo<hi){
        int m=(lo+hi)/2;
        if(code==hangul[m][0])return m;
        if(code<hangul[m][0])hi=m;else lo=m+1;
    }
    return -1;
}
static void text(int x,int y,int size,int c,const char *msg){
    const unsigned char *s=(const unsigned char *)tr(msg);
    while(*s){
        int b=*s++;
        if(b>=224 && s[0] && s[1]){
            int k=letterIndex(((b&15)<<12)|((s[0]&63)<<6)|(s[1]&63));
            const uint16_t *rows=k<0?NULL:hangul[k]+1;
            if(rows&&layers.scene)glyphSprite(95+k,x,y-size,size,c);
            else if(rows)for(int j=0;j<12;j++)for(int i=0;i<12;i++)
                if(rows[j]&(1<<i))box(x+i*size,y+(j-1)*size,size,size,c);
            x+=12*size;s+=2;
        }else if(b>=32 && b<127){
            if(layers.scene)glyphSprite(b-32,x,y,size,c);
            else for(int j=0;j<11;j++)for(int i=0;i<6;i++)
                if((glyph[b-32][j]>>i)&1)box(x+i*size,y+j*size,size,size,c);
            x+=6*size;
        }
    }
}
static void center(int y,int size,int c,const char *msg){
    const char *s=tr(msg);
    text(160-size*measure(s)/2,y,size,c,s);
}
static void panel(int x,int y,int w,int h){
    box(x-2,y-2,w+4,h+4,INK);box(x-1,y-1,w+2,h+2,RGB(152,121,74));box(x,y,w,h,INK);
    for(int i=0;i<2;i++)for(int j=0;j<2;j++)box(x-2+i*w,y-2+j*h,4,4,GOLD);
}
