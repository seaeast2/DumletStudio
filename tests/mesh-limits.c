// Exercise the last valid index and the worst case for flat-shaded vertex duplication.
#include "gles.h"
#include <assert.h>
#include <string.h>

static IsoCanvas canvas;
static int load_mesh(IsoMesh *m, unsigned nv, unsigned nf){
    FILE *f=tmpfile();
    assert(f);
    uint16_t sizes[]={nv,nf};
    IsoPoint points[]={{-8,0,0},{8,0,0},{0,16,0}};
    fwrite(sizes,sizeof sizes,1,f);
    for(unsigned i=0;i<nv;i++)fwrite(&points[i==nv-1?2:i%2],sizeof(IsoPoint),1,f);
    for(unsigned i=0;i<nf;i++){
        IsoFace t={0,1,nv-1,0xffff};
        fwrite(&t,sizeof t,1,f);
    }
    rewind(f);
    int ok=iso_read(f,m);
    fclose(f);
    return ok;
}
static void visible(void){
    for(int y=0;y<240;y++)for(int x=0;x<320;x++)if(canvas.rgb[y][x])return;
    assert(0 && "mesh was not drawn");
}
int main(void){
    IsoMesh m={0};
    assert(!load_mesh(&m,4097,1));
    assert(!load_mesh(&m,3,8193));
    assert(load_mesh(&m,4096,8192));
    iso_perspective(&canvas,&m,0,0,0,128,0,0,0);
    visible();
    assert(iso_gl_open());
    for(int mode=ISO_MESH_STANDARD;mode<=ISO_MESH_MERGED;mode++){
        memset(&canvas,0,sizeof canvas);
        iso_gl_mesh_path(mode);
        iso_gl_begin(&canvas);
        iso_gl_perspective();
        iso_gl_mesh(&m,0,0,0,128,0,0,0);
        iso_gl_dynamic(&m,m.v,32,0,0,128,0,0);
        assert(iso_gl_end(&canvas));
        visible();
    }
    iso_gl_close();
    iso_free(&m);
    puts("Mesh limits: CPU, resident, indexed and merged ES passed");
}
