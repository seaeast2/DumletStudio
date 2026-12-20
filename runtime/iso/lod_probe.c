// Host-only conversion helper. Use the shipping skin sampler and rasterizer.
#include "rig.h"
#include <stdlib.h>
#include <string.h>
static IsoCanvas ref,trial;
static IsoMesh bank[ISO_MODEL_LIMIT];
static SkRig rig;
static SkPose pose;
static int compare(const IsoMesh *a,const IsoMesh *b,int size){
    int lo[3]={512,512,512},hi[3]={-512,-512,-512};
    for(unsigned i=0;i<a->nv;i++){
        int pos[]={a->v[i].x,a->v[i].y,a->v[i].z};
        for(int j=0;j<3;j++){
            if(pos[j]<lo[j])lo[j]=pos[j];
            if(pos[j]>hi[j])hi[j]=pos[j];
        }
    }
    int span=hi[0]-lo[0]>hi[2]-lo[2]?hi[0]-lo[0]:hi[2]-lo[2];
    if(span<128)span=128;
    int radius=size*span<32*128?2:1;
    for(int dir=0;dir<16;dir++){
        memset(ref.z,0x80,sizeof ref.z);memset(trial.z,0x80,sizeof trial.z);
        iso_draw(&ref,a,160,0,210,size,dir,0,0);
        iso_draw(&trial,b,160,0,210,size,dir,0,0);
        for(int y=radius;y<240-radius;y++)for(int x=radius;x<320-radius;x++){
            int p=ref.z[y][x]!=-32640,q=trial.z[y][x]!=-32640;
            if(p==q)continue;
            IsoCanvas *other=p?&trial:&ref;
            int ok=0;
            for(int v=y-radius;v<=y+radius;v++)for(int u=x-radius;u<=x+radius;u++)
                ok|=other->z[v][u]!=-32640;
            if(!ok)return 0;
        }
    }
    return 1;
}
int main(int argc,char **argv){
    if(argc!=3)return 1;
    FILE *f=fopen(argv[1],"rb");
    if(!f)return 2;
    unsigned count=0;
    while(count<ISO_MODEL_LIMIT&&iso_read(f,bank+count))count++;
    fclose(f);
    if(strcmp(argv[2],"-")&&!sk_load(&rig,argv[2],argv[1],bank,count))return 3;
    for(unsigned i=0;i<count;i++){
        putchar(!!rig.weights[i]);
        if(rig.weights[i])fwrite(rig.weights[i],3,bank[i].nv,stdout);
    }
    fflush(stdout);
    unsigned short header[2];
    while(fread(header,4,1,stdin)==1){
        unsigned id=header[0],nf=header[1];
        static IsoFace faces[ISO_FACE_LIMIT];
        if(id>=count||!nf||nf>ISO_FACE_LIMIT||fread(faces,8,nf,stdin)!=nf)return 4;
        IsoMesh a=bank[id],b=a;b.f=faces;b.nf=nf;
        for(unsigned j=0;j<nf;j++)if(faces[j].a>=a.nv||faces[j].b>=a.nv||faces[j].c>=a.nv)return 5;
        static const int sizes[]={16,24,30,32,40,48,56,64,80,96};
        int limit=0;
        for(unsigned j=0;j<sizeof sizes/sizeof *sizes;j++){
            a.v=b.v=bank[id].v;
            if(!compare(&a,&b,sizes[j]))break;
            if(rig.weights[id]){
                int set=id==46?1:id==47?2:0;
                if(!sk_sample(&rig,&pose,bank+id,id,set,SK_ATTACK,3))break;
                a.v=b.v=pose.points;
                if(!compare(&a,&b,sizes[j]))break;
            }
            limit=sizes[j];
        }
        putchar(limit);fflush(stdout);
    }
    return 0;
}
