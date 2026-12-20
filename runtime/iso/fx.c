#include "fx.h"
#include "gles.h"
#include <string.h>
#include <stdlib.h>
static IsoFxVertex batch[6*FX_CAP];
unsigned fx_bytes(void){return sizeof(FxWorld)+sizeof batch;}
static unsigned next(uint32_t *r){*r=*r*1664525u+1013904223u;return *r>>8;}
void fx_reset(FxWorld *w,unsigned seed){
    memset(w,0,sizeof *w);w->rng=seed;w->limit=FX_CAP;
}
static void retire(FxWorld *w,FxParticle *p){p->spec=NULL;w->live--;w->died++;}
static FxParticle *weakest(FxWorld *w,int priority){
    FxParticle *victim=NULL;
    for(int i=0;i<FX_CAP;i++){
        FxParticle *p=w->pool+i;
        if(p->spec && p->spec->priority<priority){
            victim=p;priority=p->spec->priority;
            if(!priority)break;
        }
    }
    return victim;
}
void fx_quality(FxWorld *w,int limit,int reduced){
    w->reduced=reduced;
    w->limit=limit<=0?0:limit<FX_CAP?limit:FX_CAP;
    while(w->live>(unsigned)w->limit)retire(w,weakest(w,4));
}
void fx_step(FxWorld *w){
    for(int i=0;i<FX_CAP;i++){
        FxParticle *p=w->pool+i;
        if(!p->spec)continue;
        if(++p->age>=p->spec->life){retire(w,p);continue;}
        if(p->owner==FX_SOURCES+1)continue;
        p->px=p->x;p->py=p->y;p->pz=p->z;
        p->x+=p->vx;p->y+=p->vy;p->z+=p->vz;
        p->vy-=p->spec->gravity;
    }
}
static FxParticle *spawn(FxWorld *w,const FxSpec *s,IsoPoint a){
    if(!w->limit)return NULL;
    if(w->live>=(unsigned)w->limit){
        FxParticle *v=weakest(w,s->priority);
        if(!v)return NULL;
        retire(w,v);w->replaced++;
    }
    int i=0;
    while(w->pool[i].spec)i++;
    FxParticle *p=w->pool+i;
    *p=(FxParticle){s,a.x*16,a.y*16,a.z*16,a.x*16,a.y*16,a.z*16,0,0,0,0,FX_SOURCES};
    w->born++;
    if(++w->live>w->peak)w->peak=w->live;
    return p;
}
void fx_line(FxWorld *w,const FxSpec *s,IsoPoint a,IsoPoint b){
    FxParticle *p=spawn(w,s,b);
    if(!p){w->dropped++;return;}
    p->owner=FX_SOURCES+1; // fixed endpoints
    p->px=a.x*16;p->py=a.y*16;p->pz=a.z*16;
}
static void emit(FxWorld *w,const FxSpec *s,IsoPoint a,int n,uint32_t *rng,int owner){
    static const int sin16[]={0,6,11,15,16,15,11,6,0,-6,-11,-15,-16,-15,-11,-6};
    for(int i=0;i<n;i++){
        FxParticle *p=spawn(w,s,a);
        if(!p){w->dropped+=n-i;break;}
        int angle=next(rng)&15,speed=s->slow+next(rng)%(1+s->fast-s->slow);
        int dx=sin16[angle],dz=sin16[(angle+4)&15];
        if(s->shape==FX_RING){p->x+=dx*6;p->z+=dz*6;}
        int radial=s->shape==FX_CONE?speed/4:speed;
        p->vx=dx*radial/16;p->vz=dz*radial/16;
        p->vy=s->shape==FX_RING?speed/3:speed;
        p->owner=owner;
        p->px=p->x-p->vx;p->py=p->y-p->vy;p->pz=p->z-p->vz;
    }
}
void fx_emit(FxWorld *w,const FxSpec *s,IsoPoint p,int count){
    emit(w,s,p,count,&w->rng,FX_SOURCES);
}
void fx_source(FxWorld *w,int id,IsoPoint pos,int visible){
    if((unsigned)id>=FX_SOURCES)return;
    FxSource *e=w->source+id;
    const FxSpec *s=&e->spec;
    if(!s->life)return;
    int n=0;
    if(!e->started){e->started=1;e->rng=s->seed;n=s->burst;}
    else if(s->local && (pos.x!=e->pos.x||pos.z!=e->pos.z||pos.y!=e->pos.y)){
        for(int i=0;i<FX_CAP;i++){
            FxParticle *p=w->pool+i;
            if(p->spec&&p->owner==id){
                int x=(pos.x-e->pos.x)*16,y=(pos.y-e->pos.y)*16,z=(pos.z-e->pos.z)*16;
                p->x+=x;p->px+=x;p->y+=y;p->py+=y;p->z+=z;p->pz+=z;
            }
        }
    }
    e->pos=pos;e->phase+=s->rate;n+=e->phase/20;e->phase%=20;
    if(!visible){w->skipped+=n;return;}
    emit(w,s,pos,n,&e->rng,id);
}
static int mix(int a,int b,int alpha,int add,int max){
    int v=(b*alpha+a*(add?255:255-alpha)+127)/255;
    return v>max?max:v;
}
static void stamp(IsoCanvas *d,IsoPoint p,int r,FxKey k,int add){
    for(int y=p.y-r;y<=p.y+r;y++)for(int x=p.x-r;x<=p.x+r;x++){
        if((unsigned)x>=320||(unsigned)y>=240||p.z<d->z[y][x])continue;
        int c=d->rgb[y][x];
        d->rgb[y][x]=(mix(c>>11,k.r>>3,k.a,add,31)<<11)|
            (mix((c>>5)&63,k.g>>2,k.a,add,63)<<5)|mix(c&31,k.b>>3,k.a,add,31);
    }
}
static int maxabs(int a,int b){return abs(a)>abs(b)?abs(a):abs(b);}
static void quad(int n,IsoPoint a,IsoPoint b,FxKey k){
    // View plane basis (1,0,0), (0,.8,-.6). Scale to Q16.
    int dx=(a.x-b.x)*5,dy=4*(a.y-b.y)-3*(a.z-b.z);
    int len=maxabs(dx,dy),r=k.size*32768;
    int u=len?(int)(-(int64_t)dy*r/len):r,v=len?(int)((int64_t)dx*r/len):0;
    static const int order[]={0,1,2,2,1,3};
    for(int i=0;i<6;i++){
        int j=order[i],sign=(j&1)?1:-1;
        IsoPoint p=j&2?a:b;
        int h=sign*v+(len?0:j&2?r:-r);
        batch[n+i]=(IsoFxVertex){p.x*65536+sign*u,p.y*65536+h*4/5,p.z*65536-h*3/5,k.r,k.g,k.b,k.a};
    }
}
void fx_draw(FxWorld *w,IsoCanvas *dst,int cx,int cz,int gpu){
    int count[2]={0,0};
    w->submitted=w->visible=0;
    if(!w->live)return;
    for(int add=0;add<2;add++)for(int i=0;i<FX_CAP;i++){
        FxParticle *p=w->pool+i;
        const FxSpec *s=p->spec;
        if(!s||(s->add&&!w->reduced)!=add)continue;
        FxKey k=s->key[p->age*8/s->life];
        if(w->reduced)k.a/=3;
        if(!k.size||!k.a)continue;
        IsoPoint a={p->x/16-cx,p->y/16,p->z/16-cz},b=a,q,t;
        if(a.y<0||abs(a.x)>512||!iso_project(a.x,a.y,a.z,&q))continue;
        if(s->trail)b=(IsoPoint){p->px/16-cx,p->py/16,p->pz/16-cz};
        if(!iso_project(b.x,b.y,b.z,&t))continue;
        if((q.x< -64&&t.x< -64)||(q.x>384&&t.x>384)||
           (q.y< -64&&t.y< -64)||(q.y>304&&t.y>304))continue;
        if(gpu)quad(6*w->visible,a,b,k);
        else{
            int l=maxabs(q.x-t.x,q.y-t.y),r=(k.size-1)/2;
            stamp(dst,q,r,k,add);
            for(int j=1;j<=l;j++){
                IsoPoint u={q.x+(t.x-q.x)*j/l,q.y+(t.y-q.y)*j/l,q.z+(t.z-q.z)*j/l};
                stamp(dst,u,r,k,add);
            }
        }
        w->visible++;count[add]+=6;
    }
    if(gpu){
        iso_gl_particles(batch,count[0],count[1]);
        w->submitted=!!count[0]+!!count[1];
    }
}
