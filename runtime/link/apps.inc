// DLK2. The executable always lives at apps/<id>/app.gpe. No shell or argv on the wire.
enum { MAX_FILES=32, PATH_BYTES=96, APP_BYTES=25 };
typedef struct {char path[PATH_BYTES]; Entry entry;} AppFile;
typedef struct {char id[APP_BYTES]; Byte count; char paths[MAX_FILES][PATH_BYTES];} App;
typedef struct {Journal journal; App app;} Pending;
static App target;
static char selected[APP_BYTES];
static char dest[MAX_FILES][144],next[MAX_FILES][32],old[MAX_FILES][32];

static int appId(const char *id){
    size_t n=strnlen(id,APP_BYTES);
    return n && n<APP_BYTES && id[0]!='-' && id[0]!='_' &&
        strspn(id,"abcdefghijklmnopqrstuvwxyz0123456789_-")==n;
}
static int validPath(const char *p){
    size_t n=strnlen(p,PATH_BYTES);
    if(!n||n==PATH_BYTES||p[n-1]=='.'||p[n-1]=='/')return 0;
    for(size_t i=0;i<n;i++){
        if((!i||p[i-1]=='/')&&strchr("./-",p[i]))return 0;
        if(p[i]=='/'&&p[i-1]=='.')return 0;
        if(!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./",p[i]))return 0;
    }
    return 1;
}
static int setupPaths(const App *a){
    if(!a){
        memset(&target,0,sizeof target);
        target.count=COUNT;
        for(int i=0;i<COUNT;i++)snprintf(dest[i],sizeof dest[i],"../wick/%s",files[i]);
        return 1;
    }
    if(!appId(a->id)||!a->count||a->count>MAX_FILES)return 0;
    for(int i=0;i<a->count;i++){
        const char *p=a->paths[i];
        if(!validPath(p)||(!i&&strcmp(p,"app.gpe")))return 0;
        for(int k=0;k<i;k++)if(!strcasecmp(a->paths[k],p))return 0;
        snprintf(dest[i],sizeof dest[i],"apps/%s/%s",a->id,p);
        for(char *s=dest[i];*s;s++)if(*s=='/'){
            *s=0;
            int ok=directory(dest[i]);
            *s='/';
            if(!ok)return 0;
        }
    }
    target=*a;
    return 1;
}
static int installed(const char *id){
    char path[64];
    struct stat st;
    if(!appId(id))return 0;
    snprintf(path,sizeof path,"apps/%s",id);
    if(lstat(path,&st)||!S_ISDIR(st.st_mode))return 0;
    strcat(path,"/app.gpe");
    return !lstat(path,&st)&&S_ISREG(st.st_mode)&&!access(path,X_OK);
}
static void cycleApp(void){
    DIR *d=opendir("apps");
    if(!d)return;
    struct dirent *ent;
    char best[APP_BYTES]="";
    while((ent=readdir(d))){
        const char *name=ent->d_name;
        if(strcmp(name,selected)>0&&(!best[0]||strcmp(name,best)<0)&&installed(name))
            strcpy(best,name);
    }
    closedir(d);
    strcpy(selected,best); // Empty selection is the legacy Wick Tide slot.
}
