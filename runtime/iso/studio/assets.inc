// DST1 occupies the existing font slot on SD, so Link can upgrade old installs.
static char gameTitle[64],bankPath[96];
static int startScene,preferGLES;
static int token(const char *p){
    if(!*p || *p=='.'||strstr(p,".."))return 0;
    for(;*p;p++)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||
        (*p>='0'&&*p<='9')||*p=='_'||*p=='.'||*p=='-'))return 0;
    return 1;
}
static int indexRead(FILE *f){
    struct {
        char magic[4];uint16_t models,required,start,flags,letters,phrases;
        char title[64],bank[48],save[48],prefs[48];
    } meta;
    if(fread(&meta,1,224,f)!=224||memcmp(meta.magic,"DST1",4)||meta.models>ISO_MODEL_LIMIT||meta.models==0||
       meta.required>256||(meta.flags&~0xfff)||((meta.flags>>4)&15)>MUSIC_LIMIT||meta.letters>384||meta.phrases>512||
       meta.title[63]||meta.bank[47]||meta.save[47]||meta.prefs[47]||
       !token(meta.bank)||!token(meta.save)||!token(meta.prefs))return 0;
    fontCount=meta.letters;messageCount=meta.phrases;modelCount=meta.models;
    startScene=meta.start;
    trackCount=(meta.flags>>4)&15;
    preferGLES=(meta.flags&0x100)!=0;
    strcpy(gameTitle,meta.title);
    snprintf(bankPath,sizeof bankPath,"assets/%s",meta.bank);
    const char *parent="";
#ifndef _CAANOO_
    parent="../";
#endif
    snprintf(savePath,sizeof savePath,"%s%s",parent,meta.save);
    snprintf(prefPath,sizeof prefPath,"%s%s",parent,meta.prefs);
    snprintf(prefTmp,sizeof prefTmp,"%s.tmp",prefPath);
    if(fread(glyph,1,sizeof glyph,f)!=sizeof glyph||
       fread(hangul,26,fontCount,f)!=(unsigned)fontCount||
       fread(melody,1,64,f)!=64||fread(bass,1,40,f)!=40)return 0;
    for(int i=0;i<64;i++)if(melody[i]>=16)return 0;
    for(int i=0;i<40;i++)if(bass[i/8][i%8]>=16)return 0;
    for(int i=0;i<messageCount;i++){
        int k=fgetc(f),v=fgetc(f);
        if(k<1||k>=128||v<0||v>=160||fread(messages[i].key,1,k,f)!=(unsigned)k||
           fread(messages[i].value,1,v,f)!=(unsigned)v||
           (i&&strcmp(messages[i-1].key,messages[i].key)>=0))return 0;
    }
    if(meta.flags&4){
        backdropPixels=malloc(sizeof image.rgb);
        if(!backdropPixels||fread(backdropPixels,1,sizeof image.rgb,f)!=sizeof image.rgb)return 0;
    }
    if(meta.flags&0x200){
        panelCount=fgetc(f);
        if(panelCount<1||panelCount>16)return 0;
        size_t count=panelCount*PANEL_PIXELS;
        panelPixels=malloc(count*sizeof(uint16_t));
        if(!panelPixels||fread(panelPixels,sizeof(uint16_t),count,f)!=count)return 0;
    }
    if(meta.flags&0x800){
        extraBackdropCount=fgetc(f);
        if(extraBackdropCount<1||extraBackdropCount>4)return 0;
        size_t count=(size_t)extraBackdropCount*320*240;
        extraBackdropPixels=malloc(count*sizeof(uint16_t));
        if(!extraBackdropPixels||fread(extraBackdropPixels,sizeof(uint16_t),count,f)!=count)return 0;
    }
    if(meta.flags&0x400){
#ifdef _CAANOO_
        if(!readPackedMusic(f))return 0;
#else
        return 0;
#endif
    }
    if(fgetc(f)!=EOF||ferror(f))return 0;
    if(!loadLevels("levels.bin",meta.required,modelCount)||!lookupLevel(startScene)||!nodeLoad("nodes.bin"))return 0;
    if(!loadStageMeta("stage_meta.bin"))return 0;
    FILE *in=fopen(bankPath,"rb");
    if(!in)return 0;
    int ok=1;
    for(int i=0;i<modelCount;i++)
        if(!iso_read(in,model+i)||(normalCount[i]&&normalCount[i]!=model[i].nf)){ok=0;break;}
    ok=ok && fgetc(in)==EOF;fclose(in);
    if(!ok)return 0;
    if(meta.flags&1){
        in=fopen("layout.bin","rb");
        if(!in)return 0;
        uint16_t count;
        ok=fread(&count,2,1,in)==1&&count<=64&&fread(layout,12,count,in)==count&&fgetc(in)==EOF;
        fclose(in);
        if(!ok)return 0;
        placed=count;
        for(int i=0;i<placed;i++)if((unsigned)layout[i].id>=modelCount||layout[i].size<=0||layout[i].size>128)return 0;
    }
    if((meta.flags&2)&&!sk_load(&rig,"rig.bin",bankPath,model,modelCount))return 0;
    if((meta.flags&8)&&!(scenery=scenery_read("scenery.bin")))return 0;
    if(!detailOpen())return 0;
    prepareBounds();setupLighting();fxSetup();
    return 1;
}
