// Public renderer contract, on software and the PC offscreen ES driver.
#include "renderer.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
static IsoCanvas canvas;
static uint16_t expected[240][320];
static int displays;
static int show(void){displays++;return 1;}
static int fail(void){return 0;}
static IsoPoint points[]={{-30,0,0},{30,0,0},{0,50,0},{0,-50,0}};
static IsoFace faces[]={{0,1,2,0xf800},{1,0,3,0x7e0}};
static IsoMesh mesh={4,2,points,faces};

static void check(Renderer *r,FrameDesc f){
    assert(!renderer_end(r));
    assert(!renderer_begin_models(r));
    assert(!renderer_present(r,show));
    assert(!renderer_draw_mesh(r,NULL));
    assert(renderer_begin(r,f));
    assert(!renderer_begin(r,f));
    assert(renderer_end(r)); // implicit transition without a mesh
    assert(!renderer_pending(r));
    assert(!renderer_present(r,show));
    assert(renderer_begin(r,f)&&renderer_begin_models(r));
    assert(!renderer_draw_mesh(r,&(MeshDraw){.mesh=&mesh,.posed_vertices=points,.stride=1}));
    IsoMesh large=mesh;
    large.nv=ISO_VERTEX_LIMIT+1;
    assert(!renderer_draw_mesh(r,&(MeshDraw){.mesh=&large}));
    renderer_abort(r);
    for(int dynamic=0;dynamic<2;dynamic++){
        for(int transient=0;transient<2;transient++){
            for(int repeat=0;repeat<2;repeat++){
                memset(canvas.rgb,0,sizeof canvas.rgb);
                assert(renderer_begin(r,f));
                assert(renderer_begin_models(r));
                assert(!renderer_begin_models(r));
                IsoPoint scratch[4],secondPose[4];
                IsoFace lit[2],secondFaces[2];
                IsoMesh temp=mesh;
                memcpy(lit,faces,sizeof lit);
                memcpy(scratch,points,sizeof scratch);
                temp.f=lit;
                MeshDraw d={transient?&temp:&mesh,dynamic?scratch:NULL,transient,
                            f.perspective?-48:110,f.perspective?0:-160,0,128,0,0,0};
                assert(renderer_draw_mesh(r,&d));
                // Compare overwriting the same buffers with a separate second copy.
                IsoMesh second=temp;
                if(repeat){
                    memcpy(secondFaces,lit,sizeof lit);
                    memcpy(secondPose,scratch,sizeof scratch);
                    second.f=secondFaces;
                    if(transient)d.mesh=&second;
                    if(dynamic)d.posed_vertices=secondPose;
                }
                if(transient){
                    IsoMesh *target=repeat?&second:&temp;
                    target->nf=1;target->f[0].color=31;
                }
                if(dynamic)(repeat?secondPose:scratch)[2].y=30;
                d.x+=96;
                assert(renderer_draw_mesh(r,&d));
                memset(secondPose,0,sizeof secondPose);
                memset(secondFaces,0,sizeof secondFaces);
                memset(lit,0,sizeof lit);
                memset(scratch,0,sizeof scratch);
                assert(renderer_end(r));
                if(!repeat)memcpy(expected,canvas.rgb,sizeof expected);
                else assert(!memcmp(expected,canvas.rgb,sizeof expected));
                unsigned red=0,blue=0;
                for(int y=0;y<240;y++)for(int x=0;x<320;x++){
                    unsigned c=canvas.rgb[y][x];
                    red+=(c&0xf800)>0x7800;
                    blue+=(c&31)>15;
                }
                assert(red>20 && (transient?blue>20:!blue));
            }
        }
    }
    assert(renderer_begin(r,f));
    assert(renderer_begin_models(r));
    assert(renderer_draw_mesh(r,&(MeshDraw){&mesh,NULL,0,0,0,0,128,0,0,0}));
    renderer_abort(r);
    f.capture_only=0;
    memset(canvas.rgb,0,sizeof canvas.rgb);
    assert(renderer_begin(r,f)&&renderer_end(r));
    for(int y=0;y<240;y++)for(int x=0;x<320;x++)assert(!canvas.rgb[y][x]);
    assert(!renderer_begin(r,f)&&renderer_pending(r));
    assert(renderer_present(r,show)&&!renderer_present(r,show));
    assert(displays==1);displays=0;
    assert(renderer_begin(r,f)&&renderer_end(r));
    assert(!renderer_present(r,fail)&&!renderer_begin(r,f));
    renderer_close(r);renderer_close(r);
}
static void cacheOverflow(void){
    IsoMesh assets[65];
    Renderer *r=renderer_open(&canvas,1,1);
    FrameDesc f={RENDER_RESIDENT,1,ISO_MESH_STANDARD,1};
    for(unsigned i=0;i<65;i++){
        assets[i]=mesh;
        assert(renderer_begin(r,f)&&renderer_begin_models(r));
        assert(renderer_draw_mesh(r,&(MeshDraw){.mesh=&assets[i],.size=128}));
        assert(renderer_end(r));
        if(!i)memcpy(expected,canvas.rgb,sizeof expected);
        else assert(!memcmp(expected,canvas.rgb,sizeof expected));
    }
    renderer_close(r);
    faces[0].color=31;
    r=renderer_open(&canvas,1,1);
    assert(renderer_begin(r,f)&&renderer_begin_models(r));
    assert(renderer_draw_mesh(r,&(MeshDraw){.mesh=assets,.size=128}));
    assert(renderer_end(r)&&memcmp(expected,canvas.rgb,sizeof expected));
    renderer_close(r);
}
int main(void){
    IsoPoint screen;
    assert(iso_project(-1,0,350,&screen)&&screen.z==1400);
    assert(!iso_project(-1,0,351,&screen));
    assert(iso_project(-1,0,-400,&screen)&&screen.z==-1600);
    assert(!iso_project(-1,0,-401,&screen));
    // Force failure before Mesa initializes its display.
    setenv("EGL_PLATFORM","x11",1);unsetenv("DISPLAY");
    assert(!renderer_open(&canvas,1,1));
    Renderer *fallback=renderer_open(&canvas,1,0);
    assert(fallback&&!renderer_has_es(fallback));
    assert(!renderer_begin(fallback,(FrameDesc){.mode=RENDER_STREAM}));
    renderer_close(fallback);
    setenv("EGL_PLATFORM","surfaceless",1);
    for(int mode=0;mode<=2;mode++)for(int p=0;p<2;p++)
        for(int path=0;path<=(mode==RENDER_RESIDENT&&p?ISO_MESH_MERGED:0);path++){
            Renderer *r=renderer_open(&canvas,mode!=0,mode!=0);
            assert(r&&!renderer_open(&canvas,0,0));
            assert(renderer_has_es(r)==(mode!=0));
            check(r,(FrameDesc){mode,p,path,1});
        }
    cacheOverflow();
    puts("Frame state, presentation, reuse, mesh overrides and restart OK");
}
