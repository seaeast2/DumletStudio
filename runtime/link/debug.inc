// One paired client, fixed-size authenticated output and input records.
// The app is trusted native code. Input goes only to its stdin, never to a shell.
enum { RECORD=256 };
static void appTrace(const char *event,int value,int reset){
    if(testing)return;
    int f=open("link-run.log",O_WRONLY|O_CREAT|O_NOFOLLOW|(reset?O_TRUNC:O_APPEND),0600);
    if(f<0)return;
    char line[100];
    int n=snprintf(line,sizeof line,"%s %s %d\n",selected,event,value);
    if(n>0&&n<(int)sizeof line&&write(f,line,n)==n)fsync(f);
    close(f);
}
static int pump(int fd,Stream *tx,Stream *rx,int out,int in,pid_t pid,int *code){
    int live=1;
    for(;;){
        fd_set rd;FD_ZERO(&rd);FD_SET(out,&rd);
        if(live)FD_SET(fd,&rd);
        struct timeval interval={0,250000};
        int rc=select((out>fd?out:fd)+1,&rd,NULL,NULL,&interval);
        // A helper process may still hold stdout after the main app exits.
        if(!rc&&waitpid(pid,code,WNOHANG)==pid){
            close(out);if(in>=0)close(in);
            return 1;
        }
        if(rc<0&&errno==EINTR)continue;
        if(rc<0)break;
        Byte msg[RECORD]={0};
        if(FD_ISSET(out,&rd)){
            ssize_t got=read(out,msg+1,RECORD-1);
            if(got<0&&errno==EINTR)continue;
            if(got<=0)break;
            msg[0]=(Byte)got;
            if(live&&!reply(fd,tx,msg,sizeof msg,0))live=0;
        }
        if(live&&FD_ISSET(fd,&rd)){
            if(!receive(fd,rx,msg,sizeof msg,0)||!msg[0])live=0;
            else if(in>=0&&write(in,msg+1,msg[0])!=msg[0]){close(in);in=-1;}
        }
        if(!live&&in>=0){close(in);in=-1;}
    }
    if(in>=0)close(in);
    close(out);
    return 0;
}
static int runApp(int fd,Stream *tx,Stream *rx,int debug){
    if(!installed(selected))return 126;
    int out[2],in[2];
    if(debug){
        if(pipe(out))return 125;
        if(pipe(in)){close(out[0]);close(out[1]);return 125;}
    }
    appTrace("starting",debug,1);
    closeUI();
    pid_t pid=fork();
    if(!pid){
        signal(SIGPIPE,SIG_DFL);
        if(debug){
            close(in[1]);close(out[0]);
            setenv("DUMLET_DEBUG","1",1);
            if(dup2(in[0],0)<0||dup2(out[1],1)<0||dup2(out[1],2)<0)_exit(125);
            close(in[0]);close(out[1]);
        }else{
            int log=open("app-launch.log",O_CREAT|O_TRUNC|O_WRONLY|O_NOFOLLOW,0600);
            if(log>=0){dup2(log,1);dup2(log,2);close(log);}
        }
        if(chdir("apps")||chdir(selected))_exit(126);
        if(access("/usr/lib/libopengles_lite.so",R_OK)&&access("/lib/libopengles_lite.so",R_OK))
            setenv("LD_LIBRARY_PATH","./lib:../../../wick/lib",1);
        execl("./app.gpe","./app.gpe",(char *)NULL);
        _exit(127);
    }
    int code=0;
    pid_t result=-1;
    if(debug){
        close(in[0]);close(out[1]);
        fcntl(in[1],F_SETFL,O_NONBLOCK);
        if(pid>0){
            if(pump(fd,tx,rx,out[0],in[1],pid,&code))result=pid;
        }else{close(out[0]);close(in[1]);}
        appTrace("pipe closed",result,0);
    }
    if(pid>0&&result!=pid)do{result=waitpid(pid,&code,0);}while(result<0&&errno==EINTR);

    appTrace("wait status",code,0);
    if(result<=0)return 125;
    return WIFEXITED(code)?WEXITSTATUS(code):128+WTERMSIG(code);
}
