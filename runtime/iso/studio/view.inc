enum {MODEL_COUNT=ISO_MODEL_LIMIT};
enum {LIGHT_OFF,LIGHT_STATIC,LIGHT_FULL};
static IsoCanvas image,back;
#include "../../renderer/renderer.h"
#include "../../renderer/scenery.h"
static Scenery *scenery;
static Renderer *renderer;
static FrameDesc outputFrame(int perspective);
static int finishOutput(void);
static void drawMesh(MeshDraw draw){
    if(!renderer_draw_mesh(renderer,&draw))fault("mesh submission");
}
static uint16_t *backdropPixels;
static uint16_t *extraBackdropPixels;
static int extraBackdropCount;
enum { PANEL_PIXELS=320*107 };
static uint16_t *panelPixels;
static int panelCount;
static IsoMesh model[MODEL_COUNT];
typedef struct {int16_t id,x,y,z,size,turn;} Placement;
static Placement layout[64];
static int placed,modelCount,fontCount,messageCount;
static unsigned char glyph[95][11];
static uint16_t hangul[384][13];
static struct {char key[128],value[160];} messages[512];
static char prefPath[96],prefTmp[104];
static SkRig rig;
static SkPose actorPose;
static int tick,floorRGB[3],floorStyle,animated,lightPath=LIGHT_FULL,lightPreview,contrast;
static int perspectiveView,inFrame,modelPass,rendererLock,rendererError;
static int poseX,poseY,poseZ,poseTurn,poseSize,poseCeiling;
static int clipSet=-1,clipId,clipTime,stride,flash,poseSlot;
static IsoPoint anchors[7];
#include "audio.inc"
#include "meta.h"
#include "settings.inc"
#include "light.h"
static LtLamp dynamicLamp;
#include "layers.inc"
#include "canvas.inc"
static IsoPoint project(int x,int y,int z){
    IsoPoint p;
    iso_project(x-camX,y,z-camZ,&p);
    return p;
}
static void fieldLine(int x,int z,int xx,int zz,int c){
    IsoPoint a=project(x,0,z),b=project(xx,0,zz);
    if(a.z!=-32768 && b.z!=-32768)line(a.x,a.y,b.x,b.y,c);
}
static void fieldRing(int x,int z,int r,int c){
    if(abs(z-camZ)>400+r || abs(x-camX)>320+r)return;
    IsoPoint a=project(x,0,z+r);
    for(int i=1;i<=16;i++){
        IsoPoint b=project(x+sx[i&15]*r/13,0,z+sx[(i+4)&15]*r/13);
        if(a.z!=-32768 && b.z!=-32768)line(a.x,a.y,b.x,b.y,c);
        a=b;
    }
}
#ifdef STUDIO_GAME_MODULE
#define STUDIO_CORE_PROJECT 1
#include "terrain.inc"
#endif
#include "panel.inc"
#include "lighting.inc"
#ifdef STUDIO_GAME_MODULE
#include "ground.inc"
#endif
#include "visibility.inc"
#include "pose.inc"
#ifdef STUDIO_GAME_MODULE
#include "shade.inc"
#endif
#include "effects.inc"

static int layoutValue(int i,int field){
    if(i<0)return placed;
    if(i>=placed)return -1;
    Placement m=layout[i];
    switch(field){
    case 0:return m.id;
    case 1:return m.x;
    case 2:return m.y;
    case 3:return m.z;
    case 4:return m.size;
    case 5:return m.turn;
    }
    return -1;
}
static int validShape(int id){return (unsigned)id<(unsigned)modelCount||(id>=WALL && id<MAX_SHAPES);}
static int instanceOp(int id,int x,int y,int z,int size,int dir){
    if(!validShape(id)||size<1||size>256||x<0||x>=WIDTH||z<0||z>=LENGTH||y< -512||y>512)
        return fault("instance outside grid");
    prop(z/512*5+x/512,id,x,y,z,size,dir&15);
    return 0;
}
// Optional masked instances. Submission order and visibility are script-owned.
static Placement group[32];
static uint8_t groupTier[32];
static int groupCount;
static void resetView(void){
    clearTerrain();
    groupCount=0;
    memset(groupTier,0,sizeof groupTier);
    groundTheme=-1;staticDirty=1;memset(used,0,sizeof used);
    memset(anchors,0,sizeof anchors);
    detailReset();resetEffects();dynamicLamp.power=0;
}
static void triggerEffect(int x,int z){scatter(x,3,z,HEART,16);}
static int configuration(int key,int value,int apply){
    if(apply==2){storePrefs();return prefError;}
    if((unsigned)key>=PREFS)return -1;
    if(apply==1 && value>=-1 && value<=1)changePref(key,value);
    return prefs[key];
}
static int poseCommand(int set,int clip,int frame,int step,int hit,int slot){
    if(set>=SK_SETS||clip<0||clip>=SK_ACTIONS||frame<0||slot>=16)return fault("pose parameters");
    clipSet=set;clipId=clip;clipTime=frame;stride=clamp(step,-64,64);flash=hit;
    poseSlot=slot<0?-1:slot%8;poseCeiling=slot<8?2:1;
    return 0;
}
static int modelCommand(int id,int x,int y,int z,int size,int dir){
    if(!inFrame||!modelPass||!validShape(id)||size<1||size>256||x< -4096||x>4096||z< -4096||z>4096||y< -512||y>512)
        return fault("model parameters");
    if(!(dir&ISO_TURN_FINE))dir&=15;
    else dir=ISO_TURN_FINE|(dir&255);
    int set=clipSet,step=stride,hit=flash;
    clipSet=-1;stride=flash=0;
    if(!perspectiveView){
        drawMesh((MeshDraw){shape(id),NULL,0,x,y,z,size,dir,step,hit});
        return 1;
    }
    if(set<0||id>=modelCount||!rig.weights[id])return fieldMesh(id,x,y,z,size,dir,step,hit);
    if(!visible(x-camX,y-size,z-camZ,2*size,3*size,0)){stats.total++;return 0;}
    if(!sk_sample(&rig,&actorPose,model+id,id,set,clipId,clipTime))
        return fieldMesh(id,x,y,z,size,dir,step,hit);
    poseX=x;poseY=y;poseZ=z;poseTurn=dir;poseSize=size;
    stats.total++;animated=1;
    dynamicDetail(id,actorPose.points,x,y,z,size,dir,hit,poseSlot);
    animated=0;
    anchors[2]=(IsoPoint){x,y+size/2,z};
    for(int i=0;i<SK_SOCKETS;i++)anchors[3+i]=socketWorld(actorPose.sockets+i);
    return 1;
}
static int drawCommand(int op,int x,int y,int w,int h,int color){
    if(!inFrame || x< -8192||x>8192||y< -8192||y>8192||w< -8192||w>8192||h< -8192||h>8192)return fault("canvas bounds");

    switch(op){
    case 11: // Full 320x240 RGB565 extra backdrop (e.g. 2D quarter-view base map!)
        if(perspectiveView||modelPass)return fault("bitmap backdrop pass");
        if(x<0||x>=extraBackdropCount||!extraBackdropPixels)return 0;
        if(!cachedBackdrop(-10-x))memcpy(image.rgb,extraBackdropPixels+(size_t)x*320*240,sizeof image.rgb);
        showBackdrop(-10-x);
        return 1;
    case 10:
        if(perspectiveView||modelPass)return fault("bitmap panel pass");
        if(x<0||x>=panelCount)return 0;
        memcpy(image.rgb,panelPixels+x*PANEL_PIXELS,PANEL_PIXELS*sizeof(uint16_t));
        return 1;
    case 7:case 8:case 9:blendRect(op,x,y,w,h,color);break;
    case 6: // Reserved negative cache key for the project's opaque bitmap.
        if(perspectiveView||modelPass)return fault("bitmap backdrop pass");
        if(!backdropPixels)return 0;
        if(!cachedBackdrop(-1))memcpy(image.rgb,backdropPixels,sizeof image.rgb);
        showBackdrop(-1);
        return 1;
    case 4:
        if(perspectiveView||modelPass||x<1)return fault("backdrop cache key");
        return restoreBackdrop(x);
    case 5:
        if(perspectiveView||modelPass||x<1)return fault("backdrop cache key");
        saveBackdrop(x);
        return 0;
    case 0:box(x,y,w,h,color);break;
    case 1:line(x,y,w,h,color);break;
    case 2:if(w>0&&h>0&&w<=128&&h<=128)oval(x,y,w,h,color);break;
    case 3:panel(x,y,w,h);break;
    default:return fault("canvas command");
    }
    return 0;
}
static int uiString(int address,int x,int y,int size,int color,int align){
    if(!inFrame||size<1||size>6)return fault("text size");
    const char *label=dvm_string_data(vm->mem,address);
    if(!label)return 0;
    int width=measure(tr(label))*size;
    if(align==1)x-=width/2;
    if(align==2)x-=width;
    text(x,y,size,color,label);
    return width;
}
static void markerPass(void){
    EACH_MARKER(i){
        Marker *m=level->items+i;
        if(m->kind!=LV_PROP&&m->kind!=LV_NPC)continue;
        if(m->kind==LV_PROP&&!watch[i].actor.vm&&obscuresPlayer(m->a,siteX+m->x,0,siteZ+m->z,m->b))continue;
        Marker copy=*m;
        if(watch[i].actor.vm)copy.d=(m->d&~3)|watch[i].policy;
        if(watch[i].clip && rig.weights[m->a]){
            poseCommand(0,SK_HIT,6-watch[i].clip,0,1,-1);
            modelCommand(m->a,siteX+m->x,0,siteZ+m->z,m->b,m->c);
        }else fieldDetail(m->a,siteX+m->x,0,siteZ+m->z,m->b,m->c,0,0,&markerTier[i],&copy);
    }
}
static int worldCommand(int op,int x,int z,int w,int h,int c){
    if(op==23)return testing?0:iso_rumble(x);
    // Tags are project-defined. Keep stepShots() compatible with untagged games.
    if(op==18){
        if((unsigned)x>=48||!shot[x].ttl||z<1||z>30)return fault("projectile style");
        shot[x].tag=z;shot[x].rim=w;shot[x].core=h;return 0;
    }
    if(op==19)return (int)impactTags;
    if(op==20){
        if((unsigned)x>=48)return fault("projectile index");
        Missile m=shot[x];
        switch(z){
        case 0:return m.ttl;
        case 1:return m.x/4;
        case 2:return m.z/4;
        case 3:return m.dx;
        case 4:return m.dz;
        case 5:return m.tag;
        default:return fault("projectile field");
        }
    }
    if(op==13||op==14){
        if(!level||inFrame)return fault("terrain setup outside scene");
        return op==13?paintTerrain(x,z,w,h,c):setMaterial(x,z,w,h,c);
    }
    if(op==11){
        if(!level||!validShape(x)||z<0||z>=WIDTH||w<0||w>=LENGTH||h<1||h>256||groupCount==32)
            return fault("group instance");
        group[groupCount]=(Placement){x,z,0,w,h,c&15};
        return groupCount++;
    }
    if(op==10){score(x);return 0;}
    if(op==22)return musicPlay(x,z);
    if(op==24){
        IsoCamera cam=*iso_camera_get();
        cam.x=x;cam.y=z;cam.z=w;cam.yaw=h;cam.pitch=c;
        if(!cam.fov_y)cam.fov_y=45;
        if(!cam.near_z)cam.near_z=16;
        if(!cam.far_z)cam.far_z=2048;
        iso_camera_set(&cam);
        return 0;
    }
    if(op==25){
        IsoCamera cam=*iso_camera_get();
        if(x>0)cam.fov_y=x;
        if(z>0)cam.near_z=z;
        if(w>0)cam.far_z=w;
        cam.active=h!=0;
        iso_camera_set(&cam);
        return 0;
    }
    if(op==17)return previewSine(x);
    if(op==26)return stageCameraValue(x,z);
    if(op==27)return stageItemValue(x,z,w);
    if(op==6){
        dynamicLamp=(LtLamp){x,h,z,clamp(w,1,128),c>>16,(c>>8)&255,c&255,180,0,1};
        return 0;
    }
    if(!inFrame)return fault("draw outside view");
    switch(op){
    case 21:{
        if(!scenery||!modelPass||perspectiveView||h< -720||h>720||c< -180||c>180)return fault("static camera");
        StaticCamera cam;
        scenery_camera(scenery,&cam,x,z,w,h);
        if(c)scenery_pitch(&cam,c);
        if(!renderer_draw_scenery(renderer,scenery,&cam))return fault("static draw");
        return 0;
    }
    case 16:return previewMesh(x,z,w,h,c);
    case 15:return worldPanel(x,z,w,h,c);
    case 0:if(w>0&&w<=512)fieldRing(x,z,w,c);break;
    case 1:fieldLine(x,z,w,h,c);break;
    case 2:
        if(modelPass)return fault("duplicate model pass");
        flushQuads();
        if(failed||!renderer_begin_models(renderer))return fault("model pass");
        modelPass=1;break;
    case 12:
#ifndef _CAANOO_
        if(editorPreview)previewGroup|=~(unsigned)x;
#endif
        if(!modelPass||!perspectiveView)return fault("group pass");
        for(int i=0;i<groupCount;i++)if(!((unsigned)x&(1u<<i))){
            Placement m=group[i];
            fieldDetail(m.id,m.x,0,m.z,m.size,m.turn,0,0,&groupTier[i],NULL);
        }
        break;
    case 3:
        if(!modelPass||!perspectiveView)return fault("scenery pass");
        sceneryPass();markerPass();break;
    case 4:
        if(lightPath&&w>0&&w<=96)contactShade(x,z,w,clamp(h,0,36),c>=0&&level&&c<level->info.count?level->items+c:NULL);
        break;
    case 5:
        if(!poseSize||!modelPass||x<0||x>=SK_SOCKETS||z<0||z>=modelCount||w<1||w>256)return fault("attachment");
        accessory(z,actorPose.sockets+x,w,h&15);break;
    case 7:
        if(!renderer_draw_particles(renderer,&particles,camX,camZ))return fault("particle pass");
        break;
    case 8:
        for(int i=0;i<48;i++)if(shot[i].ttl){
            IsoPoint p=project(shot[i].x/4,w,shot[i].z/4);
            if(shot[i].tag){
                oval(p.x,p.y,5,5,0);oval(p.x,p.y,4,4,shot[i].rim);
                box(p.x-1,p.y-1,3,3,shot[i].core);
            }else{oval(p.x,p.y,4,4,x);oval(p.x,p.y,2,2,z);}
        }
        break;
    case 9:
        if(level && x<level->info.count && (x<0 || level->items[x].kind==LV_NPC)){
            const char *msg=x<0?level->info.title:level->items[x].text;
            if(h)center(w,1,c,msg);else text(z,w,1,c,msg);
        }
        break;
    default:return fault("world command");
    }
    return 0;
}
static int beginView(int x,int z,int time,int theme,int tintRGB,int flags){
    if(inFrame)return fault("nested view");
    METRIC(renderMetrics=(RenderMetrics){.start=render_us()});
    inFrame=1;modelPass=0;poseSize=0;clipSet=-1;flash=stride=0;
    tick=time;camX=x;camZ=z;perspectiveView=flags&1;
    int customBg=flags&2;
    if(!renderer_begin(renderer,outputFrame(perspectiveView)))return fault("renderer begin");
    layerStart();
    if(perspectiveView){
        if(!level)return fault("scene missing");
        backdropKey=0;
        if(customBg){
            static int lastBgRGB=-1;
            uint16_t bg=(((tintRGB>>16)&0xf8)<<8)|(((tintRGB>>8)&0xfc)<<3)|((tintRGB&0xff)>>3);
            if(!layers.active || lastBgRGB!=tintRGB){
                for(int py=0;py<240;py++)for(int px=0;px<320;px++)image.rgb[py][px]=bg;
                if(layers.active)layers.skyKey=0;
                lastBgRGB=tintRGB;
            }
            if(layers.active){
                showBackdrop(-2);
                iso_gl_set_fog(tintRGB,1);
            }
            dynamicLamp.power=0;
        }else{
            if(layers.active)iso_gl_set_fog(0,0);
            if(floorRGB[0]!=(tintRGB>>16)||floorRGB[1]!=((tintRGB>>8)&255)||floorRGB[2]!=(tintRGB&255))groundTheme=-1;
            floorStyle=theme;
            for(int j=0;j<3;j++)floorRGB[j]=(tintRGB>>(16-8*j))&255;
            drawGround();
            dynamicLamp.power=0;
            if(lightPath)EACH_MARKER(i){
                Marker *m=level->items+i;
                if(m->kind==LV_PROP||m->kind==LV_NPC)contactShade(siteX+m->x,siteZ+m->z,clamp(m->b/3,5,25),0,m);
            }
            missileShadows();
        }
        if(debugPhysics){
        for(int id=0;id<PH_MAX;id++)if(physics.active[id/64]&(UINT64_C(1)<<(id&63))){
            PhBody *b=physics.body+id;
            int color=b->kind==PH_SOLID?0xf800:id>=64?0xffe0:0x07ff;
            if(b->r)fieldRing(b->x,b->z,b->r,color);
            else if(abs(b->x-camX)<500 && abs(b->z-camZ)<500){
                fieldLine(b->x,b->z,b->right,b->z,color);
                fieldLine(b->x,b->back,b->right,b->back,color);
                fieldLine(b->x,b->z,b->x,b->back,color);
                fieldLine(b->right,b->z,b->right,b->back,color);
            }
        }
    }

    }else{
        if(layers.active)iso_gl_set_fog(0,0);
        memset(image.rgb,0,sizeof image.rgb);
        layers.scene=layers.active;
    }
    return 0;
}
#ifndef _CAANOO_
#include "editor_preview.inc"
#endif
static int endView(void){
    if(!inFrame)return fault("missing view");
    if(!modelPass)worldCommand(2,0,0,0,0,0);
    finishLayers();
    if(failed){renderer_abort(renderer);return -1;}
    if(finishOutput()<0)return -1;
#ifndef _CAANOO_
    if(editorPreview&&perspectiveView&&exportViewport())return -1;
#endif
    METRIC(renderMetrics.draw=render_us()-renderMetrics.start-renderMetrics.output);
    inFrame=0;frames++;
    return 0;
}
