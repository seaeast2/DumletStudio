typedef struct {Uint32 due;int initialized,skipped;} FrameClock;
static int dueToDraw(FrameClock *clock,Uint32 now,int allowSkip){
    if(!clock->initialized || (Sint32)(now-clock->due)>150){
        clock->due=now;
        clock->initialized=1;
        clock->skipped=0;
        return 1;
    }
    int skip=allowSkip && !clock->skipped && (Sint32)(now-clock->due)>=0;
    clock->skipped=skip;
    return !skip;
}
static Uint32 frameDelay(FrameClock *clock,Uint32 now){
    Sint32 wait=(Sint32)(clock->due-now);
    clock->due+=50;
    return wait>0?(Uint32)wait:0;
}
