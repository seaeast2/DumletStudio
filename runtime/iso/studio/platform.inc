#include "assets.inc"
#include <sys/time.h>
extern int primitive_main(int,char**);
static SDL_Surface *screen,*surface;
static int maxFrames,request,visibility,esOpen,recorded,expectedPos,measureTicks;
static FrameClock cadence;
static FILE *replay;
static int expected[19],frameStart,comparison,inputMs;
static unsigned tickCosts[1001],tickSamples,above50;
static int activeTest;
static int projectSetting(int key){
    switch(key){
    case 0:return startScene;
    case 1:return gpu;
    case 2:return rendererError;
    case 3:return compare;
    case 4:return lightMode;
    case 5:return visibility;
    case 6:return frameMs;
    case 7:return lightPreview;
    case 8:return contrast;
    case 9:return smoke;
    case 10:return measureTicks;
    case 11:return stats.triangles;
    case 12:return markerOf(level,LV_START,0)!=NULL;
    case 13:return particles.live;
    case 14:return particles.limit;
    case 15:return opened;
    }
    return -1;
}
static int readTrace(void){
    if(!replay)return 1;
    expectedPos=1;
    if(fread(expected,4,19,replay)!=19)return fault("incomplete input trace");
    return 1;
}
static int replayProbe(int a,int b,int c,int d,int e,int f){
    if(!replay)return 0;
    int row[]={a,b,c,d,e,f};
    for(int i=0;i<6;i++){
        if(expectedPos>=19||expected[expectedPos]!=row[i]){
            fprintf(stderr,"Trace tick=%d column=%d got=%d expected=%d\n",elapsed+1,expectedPos,row[i],expectedPos>=19?0:expected[expectedPos]);
            return fault("state mismatch");
        }
        expectedPos++;
    }
    return 0;
}
static int millis(void){
    struct timeval t;gettimeofday(&t,NULL);
    return (int)((uint32_t)t.tv_sec*1000u+t.tv_usec/1000);
}
static int percentile(int n){
    unsigned total=0;
    for(int ms=0;ms<=1000;ms++){
        total+=tickCosts[ms];
        if(total*100>=tickSamples*n)return ms;
    }
    return 1000;
}
static int peakKiB(void){
    struct rusage r;
    int peak=getrusage(RUSAGE_SELF,&r)==0?(int)r.ru_maxrss:0;
    FILE *f=fopen("/proc/self/status","r");
    if(f){
        char buf[128];
        while(fgets(buf,sizeof buf,f))if(sscanf(buf,"VmHWM: %d",&peak)==1)break;
        fclose(f);
    }
    return peak;
}
static int captureOnly,requireES;
static FrameDesc outputFrame(int perspective){
    FrameDesc frame={layers.active?RENDER_RESIDENT:gpu?RENDER_STREAM:RENDER_CPU,
                     perspective,perspective?layers.meshPath:ISO_MESH_STANDARD,captureOnly};
#ifdef _CAANOO_
    if(preferGLES)frame.mesh_path=layers.meshPath;
    frame.capture_only=!gpu&&(captureOnly||compare);
#endif
    return frame;
}
static int finishOutput(void){
    if(!renderer_end(renderer))return fault("render failed");
#ifdef _CAANOO_
    if(gpu&&!renderer_present(renderer,NULL))return fault("EGL present");
#endif
    return 0;
}
static int displayCanvas(void){
    return screen&&SDL_BlitSurface(surface,NULL,screen,NULL)>=0&&SDL_Flip(screen)>=0;
}
static int showFrame(void){
    return !renderer_pending(renderer)||renderer_present(renderer,displayCanvas);
}
static void capture(const char *name,int n){
#ifndef _CAANOO_
    char path[96];snprintf(path,sizeof path,"%s-%d.ppm",name,n);
    FILE *f=fopen(path,"wb");if(!f){fault("capture");return;}
    fprintf(f,"P6\n320 240\n255\n");
    for(int y=0;y<240;y++)for(int x=0;x<320;x++){
        unsigned c=image.rgb[y][x];
        fputc((c>>11)*255/31,f);fputc((c>>5&63)*255/63,f);fputc((c&31)*255/31,f);
    }
    if(fclose(f))fault("capture write");
#endif
}
static int wantsFrame(int view){
    static int last=-1;
    if(failed)return 0;
    int first=last!=view;last=view;
    if(replay)return measureTicks||first||elapsed%512==0;
    if(maxFrames||testing||compare||smoke)return 1;
    int catchUp=perspectiveView&&lightMode;
#ifdef _CAANOO_
    // Never skip frames on Caanoo — render every frame cleanly without stutter!
    catchUp=0;
#endif
    return dueToDraw(&cadence,SDL_GetTicks(),!first&&catchUp&&!prefs[QUALITY]);
}
static int requestRenderer(int mode){
#ifdef _CAANOO_
    if(!mode)rendererLock=0;
    if(!rendererLock&&!testing&&!smoke&&mode>=1&&mode<=3&&
       (mode==3||((mode==1)!=gpu)))request=mode;
#endif
    return request;
}
static int frameInput(void){
    if(failed||inFrame)return -1;
    elapsed++;
    if(replay){
        if(getenv("DUMLET_CAPTURE") && frames!=recorded){capture("trace",elapsed);recorded=frames;}
        if(expectedPos!=19)return fault("incomplete state probe");
        int key=expected[0];
        if(key<0){recorded=-1;return -1;}
        if(readTrace()<0)return -1;
        return key;
    }
    if(getenv("DUMLET_CAPTURE"))capture("frame",elapsed-1);
    if(!showFrame())return fault("display");
    if(smoke||maxFrames)return elapsed>=(maxFrames?maxFrames:12)?-1:0;
    if(!compare&&!testing){
        int cost=millis()-frameStart;
        frameCost(cost);
#ifdef _CAANOO_
        if(scenery&&elapsed<=50){
            static unsigned sum,over;
            sum+=cost;
            over+=cost>50;
            if(elapsed==50&&getenv("DUMLET_DEBUG"))
                fprintf(stderr,"scene backend=%s frames=50 compute_ms=%u over50=%u peakKiB=%d\n",gpu?"es":"cpu",sum,over,peakKiB());
        }
#endif
#ifndef _CAANOO_
        Uint32 wait=frameDelay(&cadence,SDL_GetTicks());
        if(wait)SDL_Delay(wait);
#else
        // No artificial sleep/delay between frames on Caanoo — run at maximum smooth FPS!
        (void)frameDelay(&cadence,SDL_GetTicks());
#endif
    }
    frameStart=millis();
    int key=controls();
    iso_rumble_poll(key<0 || (key&MENU));
    inputMs=millis()-frameStart;
    return key;
}
#include "measure.inc"
static int startDisplay(int force){
    int offline=editorPreview||(testing&&!compare&&!getenv("STUDIO_ES")&&!requireES);
    captureOnly=testing||editorPreview;
    if(!offline){
        if(SDL_Init(SDL_INIT_TIMER|SDL_INIT_JOYSTICK))return 0;
        atexit(SDL_Quit);
    }
    int requestES=!offline&&force&&!getenv("STUDIO_CPU");
    renderer=renderer_open(&image,requestES,compare||requireES);
    if(!renderer){
        fprintf(stderr,"renderer requested=gles11 failure=open required=1\n");
        return 0;
    }
    esOpen=gpu=renderer_has_es(renderer);
    rendererError=requestES&&!gpu;
    fprintf(stderr,"renderer requested=%s active=%s context_open=%d failure=%s\n",
            compare?"compare":requestES?"gles11":"cpu",gpu?"gles11":"cpu",esOpen,
            rendererError?"open":"none");
    if(scenery){
        const char *path=getenv("STUDIO_STATIC");
#ifdef _CAANOO_
        if(!path&&preferGLES&&gpu)path="prefer";
#endif
        int policy=path&&!strcmp(path,"prefer")?STATIC_PREFER_VBO:path&&!strcmp(path,"vbo")?STATIC_REQUIRE_VBO:STATIC_ARRAY;
        if(!scenery_prepare(renderer,scenery,policy))return 0;
        StaticCost cost=scenery_cost(scenery);
        fprintf(stderr,"DUV1 backend=%s vbos=%u vertices_B=%u textures_B=%u\n",gpu?"es":"cpu",cost.vbos,cost.vertex_bytes,cost.texture_bytes);
    }
    if(offline)return 1;
    if(!testing){
#ifdef _CAANOO_
        if(!gpu)
#endif
        {
            if(SDL_InitSubSystem(SDL_INIT_VIDEO))return 0;
            screen=SDL_SetVideoMode(320,240,16,SDL_SWSURFACE);
            surface=SDL_CreateRGBSurfaceFrom(image.rgb,320,240,16,640,0xf800,0x07e0,0x001f,0);
            if(!screen||!surface)return 0;
            SDL_ShowCursor(SDL_DISABLE);SDL_WM_SetCaption(gameTitle,NULL);
        }
        if(SDL_NumJoysticks())pad=SDL_JoystickOpen(0);
        if(!testing){
            SDL_AudioSpec spec={0};
            spec.freq=MUSIC_RATE;spec.callback=audio;
#ifdef _CAANOO_
            spec.format=AUDIO_S16SYS;spec.channels=2;spec.samples=1024;
#else
            spec.format=AUDIO_U8;spec.channels=1;spec.samples=512;
#endif
            if(!SDL_InitSubSystem(SDL_INIT_AUDIO)&&!SDL_OpenAudio(&spec,NULL)){
                soundOn=1;SDL_PauseAudio(0);
                char driver[64];
                if(SDL_AudioDriverName(driver,sizeof driver))fprintf(stderr,"Studio audio driver: %s\n",driver);
            }else fprintf(stderr,"Studio audio unavailable: %s\n",SDL_GetError());
        }
    }
    layers.active=gpu&&(scenery||(!lightPreview&&!getenv("STUDIO_STREAM")));
    const char *path=getenv("STUDIO_MESH");
    layers.meshPath=path&&!strcmp(path,"standard")?ISO_MESH_STANDARD:
                    path&&!strcmp(path,"flat")?ISO_MESH_FLAT:ISO_MESH_MERGED;
    return 1;
}
int main(int argc,char **argv){
    char *slash=strrchr(argv[0],'/');
    const char *name=slash?slash+1:argv[0];
    if(slash){*slash=0;if(chdir(*argv[0]?argv[0]:"/"))return 1;*slash='/';}
    FILE *index=fopen("assets/glyphs.bin","rb");
    if(!index){
        if(!access("levels.bin",F_OK)||(argc>1&&!strcmp(argv[1],"--validate")))return 2;
        argv[0]=(char*)name;
        return primitive_main(argc,argv);
    }
    debugPhysics=getenv("STUDIO_COLLIDERS")!=NULL;
    int ok=indexRead(index);fclose(index);
    if(!ok){fprintf(stderr,"Studio: invalid DST1 project or missing resources\n");return 2;}
    int force=1;
#ifdef _CAANOO_
    force=preferGLES||getenv("STUDIO_ES")!=NULL;
#endif
    if(argc>1){
        const char *opt=argv[1];
        if(!strcmp(opt,"--validate")){scenery_free(scenery);nodeClose();return musicValidate()?0:2;}
#ifndef _CAANOO_
        if(!strcmp(opt,"--editor-stage")&&argc==3){
            previewID=atoi(argv[2]);if(!lookupLevel(previewID))return 2;
            editorPreview=testing=maxFrames=1;force=0;
        }else
#endif
        if(!strcmp(opt,"--stage")&&argc==3){
            previewID=atoi(argv[2]);if(!lookupLevel(previewID))return 2;
            strcpy(savePath,"preview.sav");
        }else if(!strcmp(opt,"--es")){force=1;rendererLock=1;}
        else if(!strcmp(opt,"--require-es")){force=requireES=rendererLock=1;}
        else if(!strcmp(opt,"--cpu")){force=0;rendererLock=1;}
        else if(!strcmp(opt,"--compare")){compare=1;force=1;}
        else if(!strcmp(opt,"--visibility")){visibility=1;testing=1;}
        else if(!strcmp(opt,"--smoke")){smoke=testing=1;}
        else if(!strcmp(opt,"--frames")&&argc==3){maxFrames=atoi(argv[2]);if(maxFrames<1||maxFrames>10000)return 2;testing=1;}
        else if(!strcmp(opt,"--trace")&&argc==3){
            testing=1;replay=fopen(argv[2],"rb");if(!replay||readTrace()<0)return 2;
        }else return 2;
    }
#ifndef _CAANOO_
    if(compare)testing=1;
#endif
#if defined(STUDIO_METRICS) && defined(_CAANOO_)
    // A standalone diagnostic package exits to Link after the scripted run.
    if(argc==1&&getenv("DUMLET_DEBUG"))testing=compare=force=1;
#endif
    if(testing||compare)strcpy(savePath,"replay.sav");
    if(!testing&&!compare)readPrefs();

    if(getenv("STUDIO_CPU"))force=0;
    if(!startDisplay(force)){
        scenery_free(scenery);
        renderer_close(renderer);
        return compare||requireES?68:5;
    }
    frameStart=millis();
    int rc=runScript();
    iso_rumble_close();
    free(backdropPixels);
    free(panelPixels);
    if(replay){
        if(recorded!=-1||fgetc(replay)!=EOF)rc=1;
        if(!rc)printf("matched ticks=%d fields=18 frames=%d\n",elapsed,frames);
        fclose(replay);
    }
    if(smoke&&elapsed!=12)rc=1;
    if(testing)fprintf(stderr,"ticks=%d frames=%d peakKiB=%d\n",elapsed,frames,peakKiB());
    leaveWatch();nodeClose();sk_free(&rig);
    scenery_free(scenery);
    if(esOpen)layerClose();
    renderer_close(renderer);
    if(soundOn){musicClose();SDL_CloseAudio();}
#ifdef _CAANOO_
    for(int i=0;i<trackCount;i++)free(packedMusic[i].bytes);
#endif
    if(pad)SDL_JoystickClose(pad);
    if(surface)SDL_FreeSurface(surface);
    for(int i=0;i<modelCount;i++)iso_free(model+i);
#ifdef _CAANOO_
    if(request&&!rc){
        char path[256];snprintf(path,sizeof path,"./%s",name);
        SDL_Quit();
        execl(path,path,request==3?"--compare":request==1?"--es":"--cpu",(char*)NULL);
        _exit(81);
    }
#endif
    return rc;
}
