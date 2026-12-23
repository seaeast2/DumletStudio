// The decoder publishes contiguous U8 samples under SDL's audio lock. Only
// the mixer advances the play head. No file access or decoding in audio().
enum { MUSIC_LIMIT=8, MUSIC_RATE=22050, MUSIC_CACHE=8*1024*1024 };
typedef struct { Uint8 *pcm; int length,ready; } MusicTrack;
static MusicTrack tracks[MUSIC_LIMIT];
static int trackCount,requested=-1,playing=-1,positionPCM,gainPCM,targetPCM;
static SDL_Thread *decoder;
static SDL_sem *wakeDecoder;

#ifdef _CAANOO_
#include <tremor/ivorbisfile.h>
// DLK1 embeds compressed tracks at the end of the resource index.
typedef struct { unsigned char *bytes; uint32_t size,pos; } PackedTrack;
static PackedTrack packedMusic[MUSIC_LIMIT];
// The SDK's fmemopen cannot reliably seek to the last Ogg page. Tremor
// needs a seekable source to determine the full PCM length before playback.
static size_t packedRead(void *dst,size_t size,size_t items,void *src){
    PackedTrack *t=src;
    if(!size)return 0;
    size_t available=(t->size-t->pos)/size;
    if(items>available)items=available;
    memcpy(dst,t->bytes+t->pos,items*size);
    t->pos+=items*size;
    return items;
}
static int packedSeek(void *src,ogg_int64_t offset,int whence){
    PackedTrack *t=src;
    ogg_int64_t base=0;
    if(whence==SEEK_CUR)base=t->pos;
    else if(whence==SEEK_END)base=t->size;
    else if(whence!=SEEK_SET)return -1;
    if(offset< -base||offset>t->size-base)return -1;
    t->pos=base+offset;
    return 0;
}
static long packedTell(void *src){return ((PackedTrack *)src)->pos;}
static int packedClose(void *src){(void)src;return 0;}
static int readPackedMusic(FILE *f){
    unsigned remaining=MUSIC_CACHE;
    for(int i=0;i<trackCount;i++){
        uint32_t n;
        if(fread(&n,4,1,f)!=1 || n<4 || n>remaining)return 0;
        remaining-=n;
        unsigned char *p=malloc(n);
        if(!p||fread(p,1,n,f)!=n||memcmp(p,"OggS",4)){free(p);return 0;}
        packedMusic[i].bytes=p;
        packedMusic[i].size=n;
    }
    return trackCount>0;
}
// Retain the SDK decoder's redistribution notice in standalone ARM players.
static const char tremorNotice[] __attribute__((used)) =
"Tremor (libvorbisidec)\n"
"Copyright (c) 1994-2002, Xiph.org Foundation\n"
"\n"
"Redistribution and use in source and binary forms, with or without\n"
"modification, are permitted provided that the following conditions\n"
"are met:\n"
"\n"
"- Redistributions of source code must retain the above copyright\n"
"notice, this list of conditions and the following disclaimer.\n"
"\n"
"- Redistributions in binary form must reproduce the above copyright\n"
"notice, this list of conditions and the following disclaimer in the\n"
"documentation and/or other materials provided with the distribution.\n"
"\n"
"- Neither the name of the Xiph.org Foundation nor the names of its\n"
"contributors may be used to endorse or promote products derived from\n"
"this software without specific prior written permission.\n"
"\n"
"THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS\n"
"``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT\n"
"LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR\n"
"A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION\n"
"OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,\n"
"SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT\n"
"LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,\n"
"DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY\n"
"THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT\n"
"(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE\n"
"OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.\n";
typedef OggVorbis_File MusicFile;
static int musicOpen(MusicFile *file,const char *path,int slot){
    if(packedMusic[slot].bytes){
        ov_callbacks cb={packedRead,packedSeek,packedClose,packedTell};
        packedMusic[slot].pos=0;
        if(ov_open_callbacks(packedMusic+slot,file,NULL,0,cb)<0)return 0;
    }else{
        FILE *f=fopen(path,"rb");
        if(!f)return 0;
        if(ov_open(f,file,NULL,0)<0){fclose(f);return 0;}
    }
    vorbis_info *info=ov_info(file,0);
    int64_t frames=ov_pcm_total(file,-1);
    if(ov_streams(file)==1&&info&&info->channels==1&&info->rate==MUSIC_RATE&&
       frames>0&&frames<=MUSIC_CACHE)return (int)frames;
    ov_clear(file);return 0;
}
static void musicRelease(MusicFile *file){ov_clear(file);}
static int musicRead(MusicFile *file,int16_t *pcm,int count){
    int section;
    return ov_read(file,(char*)pcm,count*2,&section)/2;
}
#else
// libsndfile.so.1 stable read ABI. PC32 builds use runtime packages only.
typedef struct SNDFILE_tag *MusicFile;
typedef struct {int64_t frames;int samplerate,channels,format,sections,seekable;} MusicInfo;
extern MusicFile sf_open(const char *,int,MusicInfo *);
extern int64_t sf_readf_short(MusicFile,short *,int64_t);
extern int sf_close(MusicFile);
static int musicOpen(MusicFile *file,const char *path,int slot){
    (void)slot;
    enum { READ_ONLY=0x10, OGG_VORBIS=0x200060 };
    MusicInfo info={0};
    *file=sf_open(path,READ_ONLY,&info);
    if(!*file)return 0;
    if(info.format==OGG_VORBIS&&info.channels==1&&info.samplerate==MUSIC_RATE&&
       info.frames>0&&info.frames<=MUSIC_CACHE)return (int)info.frames;
    sf_close(*file);return 0;
}
static void musicRelease(MusicFile *file){sf_close(*file);}
static int musicRead(MusicFile *file,int16_t *pcm,int count){
    return (int)sf_readf_short(*file,pcm,count);
}
#endif

static int openTrack(MusicFile *file,int slot){
    char path[48];
    snprintf(path,sizeof path,"assets/track%d.ogg",slot);
    int length=musicOpen(file,path,slot);
    if(!length)fprintf(stderr,"Studio: expected 22050 Hz mono Ogg Vorbis in %s\n",path);
    return length;
}
static int musicValidate(void){
    int total=0;
    for(int i=0;i<trackCount;i++){
        MusicFile file;
        int length=openTrack(&file,i);
        if(!length)return 0;
        musicRelease(&file);
        total+=length;
    }
    if(total<=MUSIC_CACHE)return 1;
    fprintf(stderr,"Studio: decoded soundtrack exceeds 8 MiB\n");return 0;
}
static int musicDecode(void *unused){
    int allocated=0;
    int16_t buf[2048];
    (void)unused;
    while(!SDL_SemWait(wakeDecoder)){
        SDL_LockAudio();int slot=requested;SDL_UnlockAudio();
        if(slot<0)break;
        MusicTrack *track=tracks+slot;
        if(track->ready==track->length&&track->ready)continue;
        MusicFile file;
        int length=openTrack(&file,slot);
        if(!length)continue;
        if(!track->pcm&&length<=MUSIC_CACHE-allocated){
            Uint8 *data=malloc(length);
            if(data){
                allocated+=length;
                SDL_LockAudio();track->pcm=data;track->length=length;SDL_UnlockAudio();
            }
        }
        if(track->length!=length){
            musicRelease(&file);
            fprintf(stderr,"Studio: no cache for track %d\n",slot);continue;
        }
        // A short-lived cue may be interrupted. Keep its published prefix
        // intact when decoding it again, including while the mixer reads it.
        int cursor=0;
        while(cursor<length){
            int count=musicRead(&file,buf,clamp(length-cursor,1,2048));
            if(count<=0){fprintf(stderr,"Studio: short Ogg track %d\n",slot);break;}
            for(int i=0;i<count;i++)if(cursor+i>=track->ready)
                track->pcm[cursor+i]=(buf[i]+32768)>>8;
            cursor+=count;
            SDL_LockAudio();
            if(cursor>track->ready)track->ready=cursor;
            int changed=requested!=slot;
#ifdef _CAANOO_
            // Yield to the game once there is a second of audio in reserve.
            // Keep decoding at full speed during start-up or a low buffer.
            int ahead=cursor-(playing==slot?positionPCM:0);
#endif
            SDL_UnlockAudio();
            if(changed)break;
#ifdef _CAANOO_
            if(ahead>=MUSIC_RATE)SDL_Delay(10);
#endif
        }
        musicRelease(&file);
    }
    return 0;
}
static int musicPlay(int slot,int gain){
    if((unsigned)slot>=(unsigned)trackCount||(unsigned)gain>100)return fault("invalid music cue");
    if(!soundOn)return 0;
    if(!decoder){
        wakeDecoder=SDL_CreateSemaphore(0);
        if(wakeDecoder)decoder=SDL_CreateThread(musicDecode,NULL);
        if(!decoder){
            if(wakeDecoder)SDL_DestroySemaphore(wakeDecoder);
            fprintf(stderr,"Studio: audio thread unavailable: %s\n",SDL_GetError());
            return 0;
        }
    }
    SDL_LockAudio();
    int changed=requested!=slot;
    requested=slot;targetPCM=gain*32;
    SDL_UnlockAudio();
    if(changed)SDL_SemPost(wakeDecoder);
    return 0;
}
static int musicSample(void){
    if(playing!=requested&&!gainPCM){playing=requested;positionPCM=0;}
    if(playing<0)return 0;
    MusicTrack *track=tracks+playing;
    if(track->ready<=positionPCM){
        // An interrupted decoder cannot supply the rest of the outgoing fade.
        gainPCM=0;
        return 0;
    }
    if(!positionPCM&&track->ready<MUSIC_RATE/2&&track->ready<track->length)return 0;
    int target=playing==requested?targetPCM:0;
    if(gainPCM<target)gainPCM++;
    else if(gainPCM>target)gainPCM--;
    else if(!gainPCM)return 0;
    int sample=(int)track->pcm[positionPCM++]-128;
    if(positionPCM==track->length)positionPCM=0;
    return sample*gainPCM/4096;
}
static void musicClose(void){
    if(!decoder)return;
    SDL_LockAudio();requested=playing=-1;SDL_UnlockAudio();
    SDL_SemPost(wakeDecoder);
    SDL_WaitThread(decoder,NULL);SDL_DestroySemaphore(wakeDecoder);
    for(int i=0;i<trackCount;i++)free(tracks[i].pcm);
}
