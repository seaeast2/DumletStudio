#include "music.inc"
static unsigned char melody[64],bass[5][8];
// Both music sources share the swept effects voice at 22050 Hz.
// Only touch the audio thread's input controls with SDL's device lock held.
static int voice,musicAct,musicLevel=2,effectsLevel=2;
static unsigned percussion;
static void sound(int id){
    if(!soundOn)return;
    SDL_LockAudio();voice=id;SDL_UnlockAudio();
}
static void score(int act){
    if(!soundOn)return;
    SDL_LockAudio();musicAct=clamp(act,0,4);SDL_UnlockAudio();
}
static int triangle(unsigned phase){
    int x=(phase>>8)&255;
    return x<128?x-64:191-x;
}
static void audio(void *unused,Uint8 *data,int len){
    // Original eight-bar theme. Each district changes the bass and cadence.
    static const unsigned step[]={0,389,437,490,519,583,654,734,778,873,980,1038,1165,1308,1468,1555};


    static const int start[]={0,720,185,490,330,1040,250};
    static const int delta[]={0,-6,-1,2,4,-8,1};
    static int freq,remaining,slope,beat,note,decay,low;
    static unsigned leadPhase,bassPhase,fxPhase,idx;
    (void)unused;
    if(voice){
        freq=start[voice];slope=delta[voice];remaining=voice==4?4600:1400;
        percussion=voice==2?1701:0;voice=0;
    }
#ifdef _CAANOO_
    // SDL 1.2's U8 mono conversion on the Caanoo DSP consumes only half
    // the expected samples per second. Supply native S16 stereo frames.
    int16_t *out=(int16_t*)data;
    len/=2*sizeof(*out);
#endif
    for(int i=0;i<len;i++){
        int sample=0;
        if(trackCount){
            sample=musicSample()*musicLevel/2;
        }else if(musicLevel){
            if(!beat){
                beat=7350;
                if(melody[idx]){note=melody[idx];decay=22528;}
                low=bass[musicAct][idx/8];idx=(idx+1)&63;
            }
            beat--;
            leadPhase+=step[note];bassPhase+=step[low]/2;
            int lead=triangle(leadPhase)*(decay>>8);
            sample+=(lead+triangle(bassPhase)*52)*musicLevel/1024;
            if(decay)decay--;
        }
        if(remaining>0){
            fxPhase+=freq>0?freq*3:0;
            int wave=triangle(fxPhase);
            if(percussion){
                percussion=percussion*1664525u+1013904223u;
                wave=(int)(percussion>>25)-64;
            }
            sample+=(wave*remaining*effectsLevel)>>14;
            if(!(remaining&15))freq+=slope;
            remaining--;
        }
#ifdef _CAANOO_
        out[2*i]=out[2*i+1]=clamp(sample,-128,127)*256;
#else
        data[i]=clamp(sample+128,0,255);
#endif
    }
}
