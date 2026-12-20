#include "physics.h"
#include <string.h>
#include <stdlib.h>
#include <limits.h>

static int lo(int a,int b){return a<b?a:b;}
static int hi(int a,int b){return a>b?a:b;}
static int bound(int x,int a,int b){return lo(hi(x,a),b);}
static int valid(int x){return x>=-8192 && x<8192;}
static uint64_t bit(int id){return UINT64_C(1)<<(id&63);}
static int64_t square(int x){return (int64_t)x*x;}
static int cell(int x){return x>=0?x/128:-1-((-1-x)/128);}
static int bucket(int x,int z){return (x&15)+16*(z&15);}
static void indexBody(PhWorld *w,int id,int add){
    PhBody *b=w->body+id;
    int x0=cell(b->x-b->r),x1=lo(x0+15,cell(b->right+b->r));
    int z0=cell(b->z-b->r),z1=lo(z0+15,cell(b->back+b->r));
    for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){
        uint64_t *slot=w->grid[id/64]+bucket(x,z);
        if(add)*slot|=bit(id);else *slot&=~bit(id);
    }
}
void ph_reset(PhWorld *w){memset(w,0,sizeof *w);}
int ph_set(PhWorld *w,int id,PhBody b){
    if((unsigned)id>=PH_MAX){w->errors|=PH_BAD_ID;return 0;}
    if(!valid(b.x)||!valid(b.z)||!valid(b.right)||!valid(b.back)||
       b.x>b.right||b.z>b.back||(unsigned)b.r>1024||
       (b.r && (b.x!=b.right||b.z!=b.back))||b.bottom>=b.top||
       (b.kind!=PH_SOLID && b.kind!=PH_SENSOR)){
        w->errors|=PH_BAD_SHAPE;return 0;
    }
    if(w->active[id/64]&bit(id))indexBody(w,id,0);
    w->body[id]=b;indexBody(w,id,1);
    w->active[id/64]|=bit(id);
    return 1;
}
void ph_remove(PhWorld *w,int id){
    if((unsigned)id>=PH_MAX){w->errors|=PH_BAD_ID;return;}
    w->pending[id/64]|=bit(id);
}
void ph_commit(PhWorld *w){
    for(int k=0;k<2;k++){
        uint64_t mask=w->pending[k]&w->active[k];
        w->active[k]&=~mask;w->pending[k]=0;
        if(!mask)continue;
        if(!k)for(int i=0;i<64;i++)w->inside[i]&=~mask;
        while(mask){
            int i=__builtin_ctzll(mask);mask&=mask-1;
            indexBody(w,64*k+i,0);
            if(k)w->inside[i]=0;
        }
    }
}
static uint64_t candidates(PhWorld *w,int k,int x,int z,int right,int back){
    uint64_t mask=0;
    int a=cell(x),b=cell(z),c=lo(a+15,cell(right)),d=lo(b+15,cell(back));
    for(int j=b;j<=d;j++)for(int i=a;i<=c;i++)mask|=w->grid[k][bucket(i,j)];
    return mask;
}
static int overlap(const PhBody *b,int x,int z,int r){
    return square(x-bound(x,b->x,b->right))+square(z-bound(z,b->z,b->back))<=square(r+b->r);
}
// Integer square root. Scale small discriminants to retain sub-unit accuracy.
static uint64_t root64(uint64_t a){
    uint64_t n=0,b=UINT64_C(1)<<62;
    while(b>a)b>>=2;
    while(b){
        if(a>=n+b){a-=n+b;n=(n>>1)+b;}else n>>=1;
        b>>=2;
    }
    return n;
}
static void circle(PhHit *h,int x,int z,int dx,int dz,int r,int moving){
    int64_t a=square(dx)+square(dz),dot=(int64_t)x*dx+(int64_t)z*dz;
    int64_t c=square(x)+square(z)-square(r);
    if(!a || dot>=0 || c<0)return;
    int64_t disc=dot*dot-a*c;
    if(disc<0 || (moving && !disc))return;
    if(-dot>a && square(x+dx)+square(z+dz)>square(r))return;
    int shift=disc<=INT32_MAX?16:0;
    int64_t q=root64((uint64_t)disc<<(2*shift));
    int t=(((-dot<<shift)-q)<<(16-shift))/a;
    if(t>=h->time || t>PH_ONE)return;
    h->time=t;
    h->nx=x+(int)((int64_t)dx*t/PH_ONE);
    h->nz=z+(int)((int64_t)dz*t/PH_ONE);
}
static void edge(PhHit *h,int gap,int speed,int lateral,int along,int min,int max,int nx,int nz){
    if(speed<=0 || gap<0 || gap>speed)return;
    int64_t v=(int64_t)lateral*speed+(int64_t)gap*along;
    if(v<(int64_t)min*speed || v>(int64_t)max*speed)return;
    int t=(int64_t)gap*PH_ONE/speed;
    if(t<h->time){h->time=t;h->nx=nx;h->nz=nz;}
}
// Minkowski boundary consists of four face segments and four quarter circles.
// Full corner disks are subsets of the rounded box, so earliest contact wins.
static PhHit cast(const PhBody *b,int id,PhProbe p,int dx,int dz,int moving){
    PhHit h={id,PH_ONE+1,0,0};
    int x=p.x,z=p.z,r=p.r+b->r;
    if(!moving && overlap(b,x,z,p.r)){h.time=0;return h;}
    if(b->r){circle(&h,x-b->x,z-b->z,dx,dz,r,moving);return h;}
    edge(&h,b->x-r-x,dx,z,dz,b->z,b->back,-1,0);
    edge(&h,x-b->right-r,-dx,z,dz,b->z,b->back,1,0);
    edge(&h,b->z-r-z,dz,x,dx,b->x,b->right,0,-1);
    edge(&h,z-b->back-r,-dz,x,dx,b->x,b->right,0,1);
    if(r){
        circle(&h,x-b->x,z-b->z,dx,dz,r,moving);
        circle(&h,x-b->right,z-b->z,dx,dz,r,moving);
        circle(&h,x-b->x,z-b->back,dx,dz,r,moving);
        circle(&h,x-b->right,z-b->back,dx,dz,r,moving);
    }
    return h;
}
static int query(PhWorld *w,PhProbe p,int dx,int dz,unsigned kinds,int brute,int moving){
    w->count=0;
    if(!valid(p.x)||!valid(p.z)||(unsigned)p.r>1024||p.bottom>=p.top||
       dx< -8192-p.x||dx>8191-p.x||dz< -8192-p.z||dz>8191-p.z){
        w->errors|=PH_BAD_PATH;return -1;
    }
    int x=lo(p.x,p.x+dx)-p.r,z=lo(p.z,p.z+dz)-p.r;
    int a=hi(p.x,p.x+dx)+p.r,b=hi(p.z,p.z+dz)+p.r;
    for(int k=0;k<2;k++){
        if(!w->active[k])continue;
        uint64_t bits=brute?w->active[k]:candidates(w,k,x,z,a,b);
        while(bits){
            int id=k*64+__builtin_ctzll(bits);bits&=bits-1;
            PhBody *s=w->body+id;
            if(!(s->kind&kinds)||!(s->layer&p.mask)||!(p.layer&s->mask)||
               s->top<=p.bottom||p.top<=s->bottom||s->x-s->r>a||s->right+s->r<x||
               s->z-s->r>b||s->back+s->r<z)continue;
            PhHit hit=cast(s,id,p,dx,dz,moving);
            if(hit.time>PH_ONE)continue;
            int i=w->count++;
            while(i && w->hits[i-1].time>hit.time){w->hits[i]=w->hits[i-1];i--;}
            w->hits[i]=hit;
        }
    }
    return w->count;
}
int ph_sweep(PhWorld *w,PhProbe p,int dx,int dz,unsigned kinds,int brute){
    return query(w,p,dx,dz,kinds,brute,0);
}
int ph_overlap(PhWorld *w,PhProbe p,unsigned kinds){return ph_sweep(w,p,0,0,kinds,0);}
int ph_ray(PhWorld *w,PhProbe p,int x,int z){
    p.r=0;
    if(!valid(x)||!valid(z)||!valid(p.x)||!valid(p.z)){w->errors|=PH_BAD_PATH;w->count=0;return -1;}
    return ph_sweep(w,p,x-p.x,z-p.z,PH_SOLID,0);
}
// Resolve penetrations to an integer position, retaining exact edge contact.
static int recover(PhWorld *w,PhProbe *p){
    for(int pass=0;pass<8;pass++){
        if(ph_overlap(w,*p,PH_SOLID)<0)return 0;
        int i;
        for(i=0;i<w->count;i++){
            PhBody *b=w->body+w->hits[i].id;
            int x=p->x,z=p->z,r=p->r+b->r;
            int u=x-bound(x,b->x,b->right),v=z-bound(z,b->z,b->back);
            if((r && square(u)+square(v)>=square(r))||
                (!r && (x<=b->x||x>=b->right||z<=b->z||z>=b->back)))continue;
            if(u||v){
                int d=root64(square(u)+square(v));
                p->x+=u*r/d-u;p->z+=v*r/d-v;
                if(square(p->x-x+u)+square(p->z-z+v)<square(r)){
                    if(abs(u)>abs(v))p->x+=u>0?1:-1;else p->z+=v>0?1:-1;
                }
            }else{
                int gaps[]={x-b->x+r,b->right-x+r,z-b->z+r,b->back-z+r};
                int best=0;
                for(int j=1;j<4;j++)if(gaps[j]<gaps[best])best=j;
                if(best<2)p->x+=(best?1:-1)*gaps[best];
                else p->z+=(best==2?-1:1)*gaps[best];
            }
            break;
        }
        if(i==w->count)return 1;
    }
    w->errors|=PH_STUCK;return 0;
}
int ph_move(PhWorld *w,PhProbe *p,int dx,int dz){
    PhProbe v=*p;
    if(!recover(w,&v))return 0;
    for(int pass=0;pass<4 && (dx||dz);pass++){
        int n=query(w,v,dx,dz,PH_SOLID,0,1);
        if(n<0)return 0;
        if(!n){v.x+=dx;v.z+=dz;break;}
        PhHit h=w->hits[0];
        int mx=(int64_t)dx*h.time/PH_ONE,mz=(int64_t)dz*h.time/PH_ONE;
        // Face contact has an exact integral coordinate. Recover it instead
        // of losing a unit when the Q16 time rounds toward the starting point.
        PhBody *b=w->body+h.id;
        if(!b->r && !h.nz && abs(h.nx)==1)
            mx=(h.nx<0?b->x-v.r:b->right+v.r)-v.x;
        if(!b->r && !h.nx && abs(h.nz)==1)
            mz=(h.nz<0?b->z-v.r:b->back+v.r)-v.z;
        v.x+=mx;v.z+=mz;dx-=mx;dz-=mz;
        int d=h.nx*h.nx+h.nz*h.nz;
        if(!d)break;
        int64_t dot=(int64_t)dx*h.nx+(int64_t)dz*h.nz;
        if(dot>=0)break;
        // Project the remainder onto the tangent. Truncation can leave one
        // inward unit at a rounded corner, repeatedly hitting at t=0.
        dx-=dot*h.nx/d;dz-=dot*h.nz/d;
        if(dx*h.nx+dz*h.nz<0){
            if(abs(h.nx)>=abs(h.nz))dx+=h.nx>0?1:-1;
            else dz+=h.nz>0?1:-1;
        }
    }
    if(!recover(w,&v))return 0;
    *p=v;return 1;
}
int ph_events(PhWorld *w,int visitor,PhProbe from,int x,int z){
    w->eventCount=0;
    if(visitor<64||visitor>=128){w->errors|=PH_BAD_ID;return -1;}
    if(!valid(x)||!valid(z)||!valid(from.x)||!valid(from.z)){w->errors|=PH_BAD_PATH;return -1;}
    if(ph_sweep(w,from,x-from.x,z-from.z,PH_SENSOR,0)<0)return -1;
    uint64_t prev=w->inside[visitor-64],now=0;
    for(int i=0;i<w->count;i++){
        int id=w->hits[i].id;
        if(id>=64)continue;
        if(overlap(w->body+id,x,z,from.r))now|=bit(id);
        if((now&bit(id)) || !(prev&bit(id)))
            w->events[w->eventCount++]=(PhEvent){id,(prev&bit(id))?PH_STAY:PH_ENTER};
        if(!(now&bit(id)))w->events[w->eventCount++]=(PhEvent){id,PH_LEAVE};
        prev&=~bit(id);
    }
    while(prev){
        int id=__builtin_ctzll(prev);prev&=prev-1;
        w->events[w->eventCount++]=(PhEvent){id,PH_LEAVE};
    }
    w->inside[visitor-64]=now;
    return w->eventCount;
}
