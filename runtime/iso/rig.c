#include "rig.h"
#include <stdlib.h>
#include <string.h>

// DSK1 local quaternion Q14, translation Q10. Never cast unaligned file data.
typedef unsigned char Byte;
typedef struct { const Byte *p,*end; } Reader;
static unsigned word(const Byte *p){return p[0]+p[1]*256u;}
static uint32_t dword(const Byte *p){return word(p)|(word(p+2)<<16);}
static uint32_t hashBytes(uint32_t h,const Byte *p,size_t n){
    while(n--)h=(h^*p++)*16777619u;
    return h;
}
static const Byte *take(Reader *r,unsigned n){
    if(n>(unsigned)(r->end-r->p))return NULL;
    const Byte *p=r->p;r->p+=n;return p;
}
static int keyValid(const Byte *p){
    int64_t q=0,t=0;
    for(int i=0;i<7;i++){
        int a=(int16_t)word(p+2*i);
        if(i<4)q+=a*a;else t+=a*a;
    }
    return llabs(q-268435456)<65536 && t<=4098*4098;
}
static void unpack(SkMatrix *m,const Byte *p){
    int x=(int16_t)word(p),y=(int16_t)word(p+2),z=(int16_t)word(p+4),w=(int16_t)word(p+6);
    *m=(SkMatrix){{
        {16384-((y*y+z*z+4096)>>13),(x*y-w*z+4096)>>13,(x*z+w*y+4096)>>13},
        {(x*y+w*z+4096)>>13,16384-((x*x+z*z+4096)>>13),(y*z-w*x+4096)>>13},
        {(x*z-w*y+4096)>>13,(y*z+w*x+4096)>>13,16384-((x*x+y*y+4096)>>13)}},
        {(int16_t)word(p+8),(int16_t)word(p+10),(int16_t)word(p+12)}};
}
static inline int transform(const SkMatrix *a,int i,int x,int y,int z){
    return a->t[i]+((a->r[i][0]*x+a->r[i][1]*y+a->r[i][2]*z+8192)>>14);
}
static void compose(SkMatrix *out,const SkMatrix *a,const SkMatrix *b){
    for(int i=0;i<3;i++){
        for(int j=0;j<3;j++)
            out->r[i][j]=(a->r[i][0]*b->r[0][j]+a->r[i][1]*b->r[1][j]+a->r[i][2]*b->r[2][j]+8192)>>14;
        out->t[i]=transform(a,i,b->t[0],b->t[1],b->t[2]);
    }
}
static int decode(SkRig *r,const IsoMesh *models,unsigned count,uint32_t hash){
    Reader stream={r->bytes,r->bytes+r->length-4};
    const Byte *p=take(&stream,13);
    if(!p || memcmp(p,"DSK1",4) || dword(p+4)!=hash ||
       hashBytes(2166136261u,p,r->length-4)!=dword(stream.end))return 0;
    r->bones=p[8];unsigned skins=p[9];
    if(!r->bones || r->bones>SK_BONES || !skins || skins>32)return 0;
    for(int i=0;i<3;i++)if((r->socket[i]=p[10+i])>=r->bones)return 0;
    for(unsigned i=0;i<r->bones;i++){
        p=take(&stream,29);
        if(!p || *p>i || (i && !*p) || !keyValid(p+1) || !keyValid(p+15))return 0;
        r->parent[i]=*p?*p-1:0;
        unpack(r->rest+i,p+1);unpack(r->inverse+i,p+15);
    }
    for(int s=0;s<SK_SETS;s++)for(int k=0;k<SK_ACTIONS;k++){
        SkClip *c=&r->clips[s][k];
        p=take(&stream,2);
        if(!p || word(p)>240)return 0;
        if(!(c->frames=word(p)))continue;
        p=take(&stream,2);
        if(!p || p[0]>1 || p[1]>r->bones)return 0;
        c->loop=p[0];c->tracks=p[1];c->keys=stream.p;
        uint32_t seen=0;
        for(int j=0;j<c->tracks;j++){
            p=take(&stream,2);
            if(!p || *p>=r->bones || (seen&(1u<<*p)) || (p[1]!=1 && p[1]!=c->frames))return 0;
            seen|=1u<<*p;
            for(int f=0;f<p[1];f++){
                const Byte *key=take(&stream,14);
                if(!key || !keyValid(key))return 0;
            }
        }
    }
    for(unsigned j=0;j<skins;j++){
        p=take(&stream,4);
        if(!p)return 0;
        unsigned id=word(p),nv=word(p+2);
        if(id>=count || id>=SK_MODELS || r->weights[id] || !nv || nv>ISO_VERTEX_LIMIT || nv!=models[id].nv)return 0;
        p=take(&stream,3*nv);
        if(!p)return 0;
        r->weights[id]=p;r->vertices[id]=nv;
        for(unsigned i=0;i<nv;i++)if(p[3*i]>=r->bones || p[3*i+1]>=r->bones)return 0;
    }
    return stream.p==stream.end;
}
void sk_free(SkRig *r){free(r->bytes);memset(r,0,sizeof *r);}
int sk_load(SkRig *r,const char *path,const char *bank,const IsoMesh *models,unsigned count){
    FILE *f=fopen(bank,"rb");
    if(!f)return 0;
    Byte block[4096];size_t n;
    uint32_t hash=2166136261u;
    while((n=fread(block,1,sizeof block,f)))hash=hashBytes(hash,block,n);
    int ok=!ferror(f);fclose(f);
    if(!ok || !(f=fopen(path,"rb")))return 0;
    SkRig next={0};
    long size=fseek(f,0,SEEK_END)?-1:ftell(f);
    if(size>=17 && size<=131072 && !fseek(f,0,SEEK_SET)){
        next.bytes=malloc(size);
        next.length=size;
    }
    ok=next.bytes && fread(next.bytes,1,size,f)==(size_t)size && decode(&next,models,count,hash);
    fclose(f);
    if(!ok){sk_free(&next);return 0;}
    sk_free(r);*r=next;return 1;
}
static int poseFrame(const SkRig *r,SkPose *pose,const IsoMesh *m,int id,const SkClip *c,int frame){
    if((unsigned)id>=SK_MODELS || !r->weights[id] || r->vertices[id]!=m->nv)return 0;
    if(c && pose->clip==c && pose->model==id && pose->frame==frame)return 1;
    SkMatrix local[SK_BONES],world[SK_BONES],skin[SK_BONES];
    memcpy(local,r->rest,r->bones*sizeof(*local));
    if(c){
        const Byte *p=c->keys;
        for(int j=0;j<c->tracks;j++){
            unpack(local+p[0],p+2+(p[1]==1?0:frame*14));
            p+=2+p[1]*14;
        }
    }
    for(unsigned i=0;i<r->bones;i++){
        if(i)compose(world+i,world+r->parent[i],local+i);else world[i]=local[i];
        compose(skin+i,world+i,r->inverse+i);
    }
    for(int i=0;i<3;i++)pose->sockets[i]=world[r->socket[i]];
    if(r->bones>=4)memcpy(pose->legs,world+2,sizeof pose->legs);
    const Byte *w=r->weights[id];
    for(unsigned v=0;v<m->nv;v++,w+=3){
        IsoPoint p=m->v[v];
        int out[3];
        for(int i=0;i<3;i++){
            int a=transform(skin+w[0],i,p.x*8,p.y*8,p.z*8);
            if(w[2]!=255){
                int b=transform(skin+w[1],i,p.x*8,p.y*8,p.z*8);
                a=(a*w[2]+b*(255-w[2]))/255;
            }
            out[i]=(a+4)>>3;
        }
        pose->points[v]=(IsoPoint){out[0],out[1],out[2]};
    }
    pose->clip=c;pose->model=id;pose->frame=frame;
    return 1;
}
int sk_rest(const SkRig *r,SkPose *p,const IsoMesh *m,int id){return poseFrame(r,p,m,id,NULL,0);}
int sk_sample(const SkRig *r,SkPose *p,const IsoMesh *m,int id,int set,int action,int time){
    if((unsigned)set>=SK_SETS || (unsigned)action>=SK_ACTIONS || time<0)return 0;
    const SkClip *c=&r->clips[set][action];
    if(!c->frames)return 0;
    int f=c->loop?time%c->frames:time>=c->frames?c->frames-1:time;
    return poseFrame(r,p,m,id,c,f);
}
