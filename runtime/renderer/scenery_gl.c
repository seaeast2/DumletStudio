#include "scenery_internal.h"
#include <GLES/gl.h>
#include <stdlib.h>
static void unbind(void){
    glBindBuffer(GL_ARRAY_BUFFER,0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);
}
static void drop_buffers(Scenery *s){
    unbind();
    for(unsigned i=0;i<s->count;i++){
        Surface *m=s->surfaces+i;
        if(m->vertex)glDeleteBuffers(1,&m->vertex);
        if(m->index)glDeleteBuffers(1,&m->index);
        m->vertex=m->index=0;
    }
    s->cost.vbos=0;s->cost.vertex_bytes=0;
}
void static_discard(Scenery *s){
    drop_buffers(s);
    for(unsigned i=0;i<s->maps;i++){
        Map *t=s->images+i;
        if(t->texture)glDeleteTextures(1,&t->texture);
        t->texture=0;
    }
}
int static_upload(Scenery *s,int policy){
    for(unsigned i=0;i<s->maps;i++){
        Map *t=s->images+i;
        glGenTextures(1,&t->texture);
        if(!t->texture)return 0;
        glBindTexture(GL_TEXTURE_2D,t->texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,t->repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,t->repeat?GL_REPEAT:GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,256,256,0,GL_RGB,GL_UNSIGNED_SHORT_5_6_5,t->rgb);
        if(glGetError()!=GL_NO_ERROR)return 0;
        s->cost.texture_bytes+=131072;
    }
    if(policy==STATIC_ARRAY)return 1;
    for(unsigned i=0;i<s->count;i++){
        Surface *m=s->surfaces+i;
        glGenBuffers(1,&m->vertex);glGenBuffers(1,&m->index);
        glBindBuffer(GL_ARRAY_BUFFER,m->vertex);
        glBufferData(GL_ARRAY_BUFFER,m->nv*20,m->coords,GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m->index);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,m->ni*2,m->indices,GL_STATIC_DRAW);
        if(glGetError()!=GL_NO_ERROR||!m->vertex||!m->index
#ifdef STATIC_FAULT_TEST
           ||getenv("FAIL_VBO")
#endif
        ){
            drop_buffers(s);
            fprintf(stderr,"Static VBO upload failed at surface %u\n",i);
            return policy!=STATIC_REQUIRE_VBO;
        }
        s->cost.vbos++;
        s->cost.vertex_bytes+=m->nv*20+m->ni*2;
    }
    unbind();return 1;
}
void static_gl(Scenery *s,const StaticCamera *cam){
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadMatrixf(cam->projection);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadMatrixf(cam->view);
    glDisableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnable(GL_TEXTURE_2D);glEnable(GL_CULL_FACE);
    glColor4x(65536,65536,65536,65536);
    for(unsigned i=0;i<s->count;i++){
        Surface *m=s->surfaces+i;
        if(!m->visible)continue;
        glBindTexture(GL_TEXTURE_2D,s->images[m->map].texture);
        glBindBuffer(GL_ARRAY_BUFFER,m->vertex);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m->index);
        glVertexPointer(3,GL_FLOAT,0,m->vertex?NULL:m->coords);
        glTexCoordPointer(2,GL_FLOAT,0,m->vertex?(void *)(uintptr_t)(m->nv*12):m->coords+m->nv*3);
        glDrawElements(GL_TRIANGLES,m->ni,GL_UNSIGNED_SHORT,m->index?NULL:m->indices);
    }
    unbind();
    glDisable(GL_CULL_FACE);glDisable(GL_TEXTURE_2D);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);glEnableClientState(GL_COLOR_ARRAY);
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
