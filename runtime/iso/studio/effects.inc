static FxWorld particles;
static FxSpec presets[FX_COUNT];
static int fxOff,lastCast,lastSwing;
static IsoPoint oldTip;
static void fxSetup(void){
    static const unsigned color[]={0xffc552,0x44eaff,0xb6fa78,0xff5329,0xffffff,0xcbbb92,0x78ff9d,0x4ebfff,0xffb642,0x28deff,0xbfff83};
    for(int j=0;j<FX_COUNT;j++){
        int trail=j>=BLADE_FX;
        FxSpec *s=presets+j;
        *s=(FxSpec){.life=trail?4:j==DUST?8:14,.slow=16,.fast=j==DUST?23:54,
            .gravity=5,.add=j!=DUST&&j!=SPLASH,.priority=trail?3:j==DUST?0:j==EMBER?1:2,
            .trail=trail||j==HIT_SPARK||j==SPLASH||j==FEATHER};
        for(int i=0;i<8;i++){
            int size=trail?(j==ARROW_FX?2:4):j==DUST?5:3;
            unsigned c=color[j];
            int glow=i<2&&s->add?100:0;
            s->key[i]=(FxKey){1+(size-1)*(7-i)/7,clamp((c>>16)+glow,0,255),
                clamp(((c>>8)&255)+glow,0,255),clamp((c&255)+glow,0,255),(8-i)*(j==DUST?12:30)};
        }
    }
    fxOff=getenv("STUDIO_FX_OFF")!=NULL;
}
static void fxBudget(void){
    fx_quality(&particles,fxOff?0:lightMode?FX_LITE:FX_CAP,prefs[FX]);
}
static void resetEffects(void){
    fx_reset(&particles,0x1657u);fxBudget();lastCast=lastSwing=-10;
    EACH_MARKER(i)if(level->items[i].kind==LV_EMITTER)
        memcpy(&particles.source[i].spec,level->items[i].text,sizeof(FxSpec));
}
static void scatter(int x,int y,int z,int kind,int n){
    if(!fxOff&&presets[kind].life)fx_emit(&particles,presets+kind,(IsoPoint){x,y,z},n);
}
static void simulateFx(void){
    fxBudget();fx_step(&particles);
    EACH_MARKER(i){
        Marker *m=level->items+i;
        if(m->kind!=LV_EMITTER)continue;
        IsoPoint p={siteX+m->x,m->a,siteZ+m->z},q;
        if(m->b>=2){
            p=anchors[m->b];
            p.x+=m->x;p.y+=m->a;p.z+=m->z;
        }
        int visible=iso_project(p.x-camX,p.y,p.z-camZ,&q)&&
            (unsigned)q.x<320&&(unsigned)q.y<240;
        fx_source(&particles,i,p,visible);
    }
}
