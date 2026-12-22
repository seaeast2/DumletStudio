#define _GNU_SOURCE
// Dumlet Link. Paired DLK1 Wick Tide and DLK2 app deployment on little-endian ARM926.
#include <SDL.h>
#include <SDL_gfxPrimitives.h>
#include <sodium.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *const files[]={
#include "files.inc"
};
enum { COUNT=sizeof files/sizeof *files, CHUNK=16384, PORT=38270 };
typedef unsigned char Byte;
typedef crypto_secretstream_xchacha20poly1305_state Stream;
#define FINAL crypto_secretstream_xchacha20poly1305_TAG_FINAL
typedef struct {uint32_t size; Byte hash[32];} Entry;
typedef struct {Byte magic[4],challenge[24]; Entry entry[COUNT];} Manifest;
typedef struct {Byte challenge[24]; uint32_t need;} Reply;
typedef struct {uint32_t change,previous;} Journal;
static Byte key[32],plain[CHUNK],wire[CHUNK+17];
static int testing,quit;
static SDL_Surface *screen;
static SDL_Joystick *pad;
static const char *status="Waiting for PC";

static int directory(const char *name);
#include "apps.inc"

static void display(const char *message,int progress){
    if(testing)return;
    char address[64]="Waiting for Wi-Fi";
    struct ifaddrs *list=NULL;
    if(!getifaddrs(&list)){
        for(struct ifaddrs *p=list;p;p=p->ifa_next){
            if(!p->ifa_addr||p->ifa_addr->sa_family!=AF_INET||
               !(p->ifa_flags&IFF_UP)||(p->ifa_flags&IFF_LOOPBACK))continue;
            struct sockaddr_in *ip=(struct sockaddr_in *)p->ifa_addr;
            snprintf(address,sizeof address,"%s  /  %d",inet_ntoa(ip->sin_addr),PORT);
            break;
        }
        freeifaddrs(list);
    }
    boxColor(screen,0,0,319,239,0x0b162bff);
    boxColor(screen,0,0,319,3,0x48dbbaff);
    stringColor(screen,20,22,"D U M L E T   /   L I N K",0x48dbbaff);
    stringColor(screen,20,48,selected[0]?selected:"Wick Tide",0xadc2dfff);
    boxColor(screen,16,77,303,167,0x172c47ff);
    stringColor(screen,28,91,address,0xffffffff);
    stringColor(screen,28,121,message,0xffd38aff);
    boxColor(screen,28,145,290,149,0x304969ff);
    if(progress>0)boxColor(screen,28,145,28+262*progress/100,149,0x48dbbaff);
    stringColor(screen,20,193,"A  Run     X  Next app",0xffffffff);
    stringColor(screen,20,213,"B  Exit Link            v2.1",0xadc2dfff);
    SDL_Flip(screen);
}
static int ui(void){
    if(testing)return 1;
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_JOYSTICK)<0)return 0;
    screen=SDL_SetVideoMode(320,240,16,SDL_SWSURFACE);
    if(!screen)return 0;
    SDL_ShowCursor(SDL_DISABLE);
    if(SDL_NumJoysticks()>0)pad=SDL_JoystickOpen(0);
    return 1;
}
static void closeUI(void){
    if(testing)return;
    if(pad)SDL_JoystickClose(pad);
    pad=NULL;screen=NULL;SDL_Quit();
}
static int input(void){
    if(testing)return 0;
    SDL_Event e;
    int play=0;
    while(SDL_PollEvent(&e)){
        if((e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==1)||
           (e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_TAB)){cycleApp();display("Ready",0);}
        if(e.type==SDL_QUIT||(e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==2)||
           (e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_ESCAPE))quit=1;
        if((e.type==SDL_JOYBUTTONDOWN&&e.jbutton.button==0)||
           (e.type==SDL_KEYDOWN&&e.key.keysym.sym==SDLK_RETURN))play=1;
    }
    return play;
}
static int transfer(int fd,void *data,size_t n,int sending){
    Byte *p=data;
    while(n){
        ssize_t got=sending?send(fd,p,n,0):recv(fd,p,n,0);
        if(got<0&&errno==EINTR)continue;
        if(got<=0)return 0;
        p+=got;n-=got;
    }
    return 1;
}
static int receive(int fd,Stream *s,void *out,size_t n,Byte tag){
    Byte actual;
    if(n>CHUNK||!transfer(fd,wire,n+17,0))return 0;
    return !crypto_secretstream_xchacha20poly1305_pull(s,out,NULL,&actual,wire,n+17,NULL,0)&&actual==tag;
}
static int reply(int fd,Stream *s,const void *data,size_t n,Byte tag){
    return n<=CHUNK&&!crypto_secretstream_xchacha20poly1305_push(s,wire,NULL,data,n,NULL,0,tag)&&
           transfer(fd,wire,n+17,1);
}
static int exact(const char *name,void *buf,size_t size){
    FILE *f=fopen(name,"rb");
    if(!f)return 0;
    int ok=fread(buf,1,size,f)==size&&fgetc(f)==EOF&&!ferror(f);
    fclose(f);return ok;
}
static int directory(const char *name){
    struct stat st;
    if(!mkdir(name,0755))return 1;
    return errno==EEXIST&&!lstat(name,&st)&&S_ISDIR(st.st_mode);
}
static int finish(FILE *f,int ok){
    if(ok&&(fflush(f)||fsync(fileno(f))))ok=0;
    return !fclose(f)&&ok;
}
static int removeIfPresent(const char *path){return !unlink(path)||errno==ENOENT;}
#include "debug.inc"
static int recover(void){
    Journal j;
    if(!access("pending",F_OK)){
        if(exact("pending",&j,sizeof j))setupPaths(NULL);
        else{
            Pending pending;
            if(!exact("pending",&pending,sizeof pending)||!setupPaths(&pending.app))return 0;
            j=pending.journal;
        }
        for(int i=0;i<target.count;i++){
            if(!(j.change&(1u<<i)))continue;
            if(j.previous&(1u<<i)){
                if(!access(old[i],F_OK)){
                    if(rename(old[i],dest[i]))return 0;
                }else if(errno!=ENOENT||access(dest[i],F_OK))return 0;
            }else if(!removeIfPresent(dest[i]))return 0;
        }
        sync();
        if(unlink("pending"))return 0;
    }else if(errno!=ENOENT)return 0;
    for(int i=0;i<MAX_FILES;i++)
        if(!removeIfPresent(next[i])||!removeIfPresent(old[i]))return 0;
    return 1;
}
static int install(Journal j){
    if(!j.change)return 1;
    FILE *f=fopen("pending.tmp","wb");
    Pending pending={j,target};
    size_t size=target.id[0]?sizeof pending:sizeof j;
    if(!f||!finish(f,fwrite(&pending,size,1,f)==1)||rename("pending.tmp","pending"))return 0;
    sync();
    for(int i=0;i<target.count;i++)if(j.change&(1u<<i)){
        if((j.previous&(1u<<i))&&rename(dest[i],old[i]))return 0;
        if(rename(next[i],dest[i]))return 0;
    }
    sync();
    if(unlink("pending"))return 0;
    sync();
    return recover();
}
static int matches(int i,const Entry *entry){
    FILE *f=fopen(dest[i],"rb");
    if(!f)return 0;
    crypto_hash_sha256_state hash;
    crypto_hash_sha256_init(&hash);
    size_t n;
    while((n=fread(plain,1,CHUNK,f)))crypto_hash_sha256_update(&hash,plain,n);
    Byte sum[32];crypto_hash_sha256_final(&hash,sum);
    int ok=!ferror(f)&&!sodium_memcmp(entry->hash,sum,32);
    fclose(f);return ok;
}
static int storeFile(int fd,Stream *rx,int i,const Entry *e){
    int tmp=open(next[i],O_CREAT|O_EXCL|O_WRONLY,0600);
    if(tmp<0)return 0;
    FILE *f=fdopen(tmp,"wb");
    if(!f){close(tmp);return 0;}
    crypto_hash_sha256_state hash;
    crypto_hash_sha256_init(&hash);
    for(unsigned left=e->size;left;){
        unsigned n=left>CHUNK?CHUNK:left;
        input();
        if(quit||!receive(fd,rx,plain,n,0))return finish(f,0);
        if(!testing&&target.id[0]&&!i&&left==e->size&&
           (n<52||memcmp(plain,"\177ELF\1\1",6)||plain[18]!=40||plain[19]))return finish(f,0);
        if(fwrite(plain,1,n,f)!=n)return finish(f,0);
        crypto_hash_sha256_update(&hash,plain,n);
        left-=n;
    }
    Byte sum[32];crypto_hash_sha256_final(&hash,sum);
    if(!finish(f,!sodium_memcmp(e->hash,sum,32)))return 0;
    if(!i&&chmod(next[i],0755)&&access(next[i],X_OK))return 0;
    return 1;
}
static char appStatus[40];
static int session(int fd){
    Stream tx,rx;
    Byte header[24];
    Reply response;
    Manifest manifest;
    if(crypto_secretstream_xchacha20poly1305_init_push(&tx,header,key)||
       !transfer(fd,header,24,1)||!transfer(fd,response.challenge,24,0)||
       crypto_secretstream_xchacha20poly1305_init_pull(&rx,response.challenge,key)||
       !receive(fd,&rx,&manifest,sizeof manifest,0)||
       sodium_memcmp(manifest.challenge,header,24))return 0;
    AppFile entries[MAX_FILES];
    int app=!memcmp(manifest.magic,"DLK2",4);
    if(app){
        App a;memset(&a,0,sizeof a);
        const Byte *info=(const Byte *)manifest.entry;
        memcpy(a.id,info,APP_BYTES);
        a.count=info[APP_BYTES];
        if(!a.count||a.count>MAX_FILES||!receive(fd,&rx,entries,sizeof(AppFile)*a.count,0))return 0;
        for(int i=0;i<a.count;i++)memcpy(a.paths[i],entries[i].path,PATH_BYTES);
        if(!setupPaths(&a))return 0;
    }else if(memcmp(manifest.magic,"DLK1",4)||!setupPaths(NULL))return 0;
    display("Checking game files",0);
    Journal j={0,0};
    uint32_t total=0;
    for(int i=0;i<target.count;i++){
        Entry *e=app?&entries[i].entry:manifest.entry+i;
        if(!e->size||e->size>8*1024*1024||(total+=e->size)>16*1024*1024)return 0;
        struct stat st;
        if(!lstat(dest[i],&st)){
            if(!S_ISREG(st.st_mode))return 0;
            j.previous|=1u<<i;
            if(st.st_size==(off_t)e->size&&matches(i,e))continue;
        }else if(errno!=ENOENT)return 0;
        j.change|=1u<<i;
    }
    response.need=j.change;
    if(!reply(fd,&tx,&response,sizeof response,0))return 0;
    for(int i=0;i<target.count;i++)if(j.change&(1u<<i)){
        display(app?target.paths[i]:files[i],100*i/target.count);
        if(!storeFile(fd,&rx,i,app?&entries[i].entry:manifest.entry+i))return 0;
    }
    Byte start;
    if(!receive(fd,&rx,&start,1,FINAL)||start>(app?3:1))return 0;
    display("Saving to SD",100);
    if(!install(j))return 0;
    strcpy(selected,target.id);
    if(!reply(fd,&tx,"OK",2,start>=2?0:FINAL))return 1;
    if(start>=2){
        display("Starting app",100);
        Byte code=runApp(fd,&tx,&rx,start==3);
        Byte result[RECORD]={0,code};
        if(start==3)reply(fd,&tx,result,sizeof result,FINAL);
        else reply(fd,&tx,&code,1,FINAL);
        snprintf(appStatus,sizeof appStatus,"App exit %u",code);
        return 3;
    }
    return start?2:1;
}
static int runGame(void){
    for(int i=0;i<target.count;i++)if(access(dest[i],R_OK))return -1;
    if(access(dest[0],X_OK))return -1;
    closeUI();
    pid_t pid=fork();
    if(pid==0){
        signal(SIGPIPE,SIG_DFL);
        if(!chdir("../wick"))execl("./wick.gpe","./wick.gpe",(char *)NULL);
        _exit(127);
    }
    int code;
    pid_t result=-1;
    if(pid>0)do{result=waitpid(pid,&code,0);}while(result<0&&errno==EINTR);
    if(!ui())exit(3);
    return result>0&&WIFEXITED(code)?WEXITSTATUS(code):127;
}
// Reopening the Caanoo SDL framebuffer in the old process can hang. Send
// the result first, then start a fresh receiver image like the Wick launcher.
static void resumeApp(int launcher){
    if(testing)return;
    appTrace("restarting",launcher,0);
    execl("./DumletLink.gpe","./DumletLink.gpe",launcher?"--resume-link":"--resume",
          selected,appStatus,(char *)NULL);
    _exit(3);
}
int main(int argc,char **argv){
    // The emulator test path has no video hardware or LAN listener.
    int launcher=argc==3&&!strcmp(argv[1],"--launcher");
    char message[40];
    if(launcher&&atoi(argv[2])){
        snprintf(message,sizeof message,"Wick exit %d - wick-launch.log",atoi(argv[2]));
        status=message;
    }
    if(argc==4&&(!strcmp(argv[1],"--resume-link")||!strcmp(argv[1],"--resume"))&&appId(argv[2])){
        launcher=!strcmp(argv[1],"--resume-link");
        strcpy(selected,argv[2]);
        status=argv[3];
    }
    testing=argc==2&&!strcmp(argv[1],"--loopback-test");
    char *slash=strrchr(argv[0],'/');
    if(slash){*slash=0;if(chdir(argv[0]))return 1;}
    if(sodium_init()<0||!exact("pair.key",key,sizeof key))return 2;
    setupPaths(NULL);
    for(int i=0;i<MAX_FILES;i++){
        snprintf(next[i],32,"update-%d.new",i);
        snprintf(old[i],32,"update-%d.old",i);
    }
    if(selected[0])appTrace("starting UI",launcher,0);
    if(!ui())return 3;
    signal(SIGPIPE,SIG_IGN);
    int sock=socket(AF_INET,SOCK_STREAM,0),one=1;
    struct sockaddr_in addr;memset(&addr,0,sizeof addr);
    addr.sin_family=AF_INET;addr.sin_port=htons(PORT);
    addr.sin_addr.s_addr=htonl(testing?INADDR_LOOPBACK:INADDR_ANY);
    if(sock<0||setsockopt(sock,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one)||
       bind(sock,(struct sockaddr *)&addr,sizeof addr)||listen(sock,2))return 4;
    fcntl(sock,F_SETFD,FD_CLOEXEC);
    if(!directory("apps")||!directory("../wick")||!directory("../wick/assets")||!recover())return 5;
    display(status,0);
    if(selected[0])appTrace("ready",launcher,0);
    if(testing){puts("Ready");fflush(stdout);}
    int count=0;
    while(!quit){
        int play=input();
        fd_set rd;FD_ZERO(&rd);FD_SET(sock,&rd);
        struct timeval timeout={0,100000};
        if(!play&&!quit&&select(sock+1,&rd,NULL,NULL,&timeout)>0){
            int fd=accept(sock,NULL,NULL);
            if(fd<0)continue;
            struct timeval limit={5,0};
            setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&limit,sizeof limit);
            setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&limit,sizeof limit);
            fcntl(fd,F_SETFD,FD_CLOEXEC);
            int rc=session(fd);
            close(fd);
            if(rc==3)resumeApp(launcher);
            if(!rc&&!recover()){closeUI();return 6;}
            status=rc==3?appStatus:rc?"Installed":"Update failed - retry";
            play=rc==2;
            display(status,rc?100:0);
        }
        if(play&&!quit){
            if(selected[0]){
                display("Starting app",100);
                int result=runApp(-1,NULL,NULL,0);
                snprintf(appStatus,sizeof appStatus,"App exit %d",result);
                resumeApp(launcher);
                status=appStatus;display(status,0);
                continue;
            }
            setupPaths(NULL);
            display("Starting Wick Tide",100);
            if(launcher&&!access(dest[0],X_OK)){
                close(sock);
                closeUI();
                return 42; // Ask Link.gpe to run the game and restart Link.
            }
            int rc=runGame();
            status=rc<0?"Install with make deploy":rc?"Game exited with error":"Waiting for PC";
            if(testing){printf("Game exit %d\n",rc);fflush(stdout);}
            display(status,0);
        }
        if(++count%20==0)display(status,0);
    }
    close(sock);closeUI();return 0;
}
