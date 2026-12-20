enum { QUALITY, FX, MUSIC, SOUND, METER, LANGUAGE, PREFS };
static int prefs[PREFS]={0,0,2,2,0,1};
static const int choices[PREFS]={3,2,4,4,2,2};
static int lightMode,overruns,stableFrames,frameMs,prefError;
static void applyPrefs(void){
    if(soundOn)SDL_LockAudio();
    musicLevel=prefs[MUSIC];effectsLevel=prefs[SOUND];
    if(soundOn)SDL_UnlockAudio();
    lightMode=prefs[QUALITY]==2;overruns=stableFrames=0;
}
static void readPrefs(void){
    FILE *f=fopen(prefPath,"rb");
    if(!f)return;
    unsigned char b[PREFS+1];
    int ok=fread(b,1,sizeof b,f)==sizeof b && b[0]==1;
    fclose(f);
    if(!ok)return;
    for(int i=0;i<PREFS;i++)if(b[i+1]>=choices[i])return;
    for(int i=0;i<PREFS;i++)prefs[i]=b[i+1];
    applyPrefs();
}
static void changePref(int i,int direction){
    if((unsigned)i>=PREFS)return;
    prefs[i]=(prefs[i]+choices[i]+direction)%choices[i];
    applyPrefs();
    sound(3);
}
static void storePrefs(void){
    if(testing || smoke)return;
    FILE *f=fopen(prefTmp,"wb");
    prefError=1;
    if(!f)return;
    unsigned char b[PREFS+1]={1};
    for(int i=0;i<PREFS;i++)b[i+1]=prefs[i];
    int ok=fwrite(b,1,sizeof b,f)==sizeof b;
    if(!fclose(f) && ok && !rename(prefTmp,prefPath))prefError=0;
}
// Only change scenery detail. Simulation, hurt boxes, warnings and projectiles
// stay identical. Separate thresholds prevent oscillation at the frame budget.
static void frameCost(int ms){
    frameMs=ms;
    if(!perspectiveView || prefs[QUALITY])return;
    if(ms>47){
        stableFrames=0;
        if(overruns<10)overruns++;
        if(overruns>=8)lightMode=1;
    }else{
        if(overruns)overruns--;
        if(ms<32 && lightMode){
            if(++stableFrames>=160){lightMode=0;stableFrames=0;}
        }else stableFrames=0;
    }
}
