// Compare scanline fragments across a 512-unit world seam with point queries.
#include "../runtime/iso/light.h"
#include <stdio.h>
#include <assert.h>

static LtScene scene;
int main(void){
    LtScene *s=&scene;
    unsigned hash=2166136261u,checked=0;
    uint16_t pixels[320],split[320];
    for(int radius=8;radius<=128;radius+=5){
        LtLamp *l=s->lamp;
        *l=(LtLamp){510,3,512,radius,255,121,34,230,0,1};
        s->walls=1;
        s->wall[0]=(LtWall){520,469,521,530,0,48};
        lt_bake(s,0);
        for(int z=383;z<=641;z++){
            for(int i=0;i<320;i++)pixels[i]=split[i]=(uint16_t)(i*131+z*743+radius);
            int step=3000+(z%17)*200;
            int start=512*4096-137*step;
            if(abs(z-l->z)<radius){
                lt_span(s,0,pixels,0,320,start,step,z);
                lt_span(s,0,split,0,137,start,step,z);
                lt_span(s,0,split,137,320,512*4096,step,z);
            }
            for(int i=0;i<320;i++){
                int x=(start+i*step)>>12;
                int power=lt_weight(s,0,x,z)*l->power>>8;
                assert(pixels[i]==split[i]);
                unsigned c=(uint16_t)(i*131+z*743+radius);
                assert(pixels[i]==lt_add(c,l,power));
                if(x>521&&z>=469&&z<=530)assert(pixels[i]==c);
                hash=(hash^pixels[i])*16777619u;checked++;
            }
        }
    }
    printf("split samples=%u difference=0 hash=%08x\n",checked,hash);
}
