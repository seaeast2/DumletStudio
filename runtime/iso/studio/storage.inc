// Fixed-size little-endian word records. Schema and migrations belong to scripts.
// The caller validates both primary and backup before choosing the rotation policy.
static int words[256],wordCount;
static char savePath[96]="save.dat";
static int readWords(int backup){
    char path[128];snprintf(path,sizeof path,"%s%s",savePath,backup?".bak":"");
    FILE *file=fopen(path,"rb");
    wordCount=0;
    if(!file)return 0;
    size_t n=fread(words,1,sizeof words,file);
    int ok=n>0 && !(n%4) && fgetc(file)==EOF && !ferror(file);
    fclose(file);
    return wordCount=ok?n/4:0;
}
static int writeWords(int count,int rotate){
    if(editorPreview)return 1;
    if(count<1||count>256)return fault("save length");
    char tmp[128],backup[128];
    snprintf(tmp,sizeof tmp,"%s.tmp",savePath);
    snprintf(backup,sizeof backup,"%s.bak",savePath);
    FILE *file=fopen(tmp,"wb");
    if(!file)return 0;
    int ok=fwrite(words,4,count,file)==(unsigned)count&&!fflush(file)&&!fsync(fileno(file));
    if(fclose(file)||!ok)return 0;
    if(rotate && rename(savePath,backup))return 0;
    if(rename(tmp,savePath)==0)return 1;
    if(rotate)rename(backup,savePath);
    return 0;
}
