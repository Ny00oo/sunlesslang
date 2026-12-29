#include "watchdog.h"
#include "winhost.h"
#if defined(_WIN32) && !defined(SUNLESS_WIN_CHECK) && !defined(SUNLESS_CONSOLE_ONLY)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static volatile LONG audio_paused;
void win_audio_suspend(bool paused){InterlockedExchange(&audio_paused,paused?1:0);}
#include <mmsystem.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>

// Clip memory never aliases the VM heap. Decode before taking the mixer lock.
enum { RATE=44100, BLOCK=441, BUFFERS=6, SLOTS=8, VOICES=8, LIMIT_PCM=8388608 };
typedef struct {
    int16_t *pcm;
    unsigned rate,channels,frames;
} Clip;
typedef struct {
    unsigned used,volume,hz;
    int slot; // -1 for a synthesized voice
    uint64_t phase;
    unsigned elapsed,length;
} Voice;
static Clip clips[SLOTS];
static Voice voices[VOICES];
static SRWLOCK lock=SRWLOCK_INIT;
static HANDLE shutdown_event,thread;
static unsigned le16(const unsigned char *p){return p[0]|((unsigned)p[1]<<8);}
static unsigned le32(const unsigned char *p){return le16(p)|(le16(p+2)<<16);}

static bool allocate_pcm(Clip *clip,long rate,int channels,int64_t frames){
    if(rate<8000||rate>192000||(channels!=1&&channels!=2)||
       frames<1||frames>LIMIT_PCM/(2*channels)) return false;
    clip->rate=(unsigned)rate;
    clip->frames=(unsigned)frames;
    clip->channels=(unsigned)channels;
    clip->pcm=malloc((size_t)frames*channels*2);
    return clip->pcm!=NULL;
}

static bool decode_wav(Clip *clip,const unsigned char *p,size_t size){
    if(size<12||le32(p+4)!=size-8||memcmp(p+8,"WAVE",4)) return false;
    const unsigned char *fmt=NULL,*samples=NULL;
    size_t bytes=0;
    unsigned chunks=0;
    for(size_t pos=12;pos<size;){
        if(!(chunks++&255)&&watch_poll()) return false;
        if(size-pos<8) return false;
        const unsigned char *chunk=p+pos;
        size_t n=le32(chunk+4);
        pos+=8;
        if(n>size-pos||n+(n&1)>size-pos) return false;
        if(!memcmp(chunk,"fmt ",4)){
            if(fmt||n<16) return false;
            fmt=p+pos;
        }else if(!memcmp(chunk,"data",4)){
            if(samples) return false;
            samples=p+pos;
            bytes=n;
        }
        pos+=n+(n&1);
    }
    if(!fmt||!samples||le16(fmt)!=1) return false;
    unsigned channels=le16(fmt+2),rate=le32(fmt+4),bits=le16(fmt+14);
    if((channels!=1&&channels!=2)||(bits!=8&&bits!=16&&bits!=24&&bits!=32)) return false;
    unsigned stride=bits/8,align=channels*stride;
    if(le16(fmt+12)!=align||rate>192000||le32(fmt+8)!=rate*align||bytes%align||
       !allocate_pcm(clip,rate,channels,bytes/align)) return false;
    for(size_t i=0;i<bytes;i+=stride){
        if(!(i&16383)&&watch_poll()) return false;
        int value=bits==8?((int)samples[i]-128)*256:(int)le16(samples+i+stride-2);
        clip->pcm[i/stride]=(int16_t)(value>32767?value-65536:value);
    }
    return true;
}

typedef struct {const unsigned char *p;size_t size,pos;} Input;
static size_t read_memory(void *dst,size_t unit,size_t count,void *opaque){
    Input *in=opaque;
    if(!unit) return 0;
    size_t available=(in->size-in->pos)/unit;
    if(count>available) count=available;
    memcpy(dst,in->p+in->pos,count*unit);
    in->pos+=count*unit;
    return count;
}
static int seek_memory(void *opaque,ogg_int64_t offset,int origin){
    Input *in=opaque;
    if(origin!=SEEK_SET&&origin!=SEEK_CUR&&origin!=SEEK_END) return -1;
    int64_t base=origin==SEEK_SET?0:(int64_t)(origin==SEEK_CUR?in->pos:in->size);
    if(offset < -base||offset>(int64_t)in->size-base) return -1;
    in->pos=(size_t)(base+offset);
    return 0;
}
static long tell_memory(void *opaque){return (long)((Input*)opaque)->pos;}

static bool decode_vorbis(Clip *clip,const unsigned char *p,size_t size){
    Input input={p,size,0};
    ov_callbacks callbacks={read_memory,seek_memory,NULL,tell_memory};
    OggVorbis_File file;
    if(ov_open_callbacks(&input,&file,NULL,0,callbacks)<0) return false;
    vorbis_info *info=ov_info(&file,0);
    bool ok=info&&ov_streams(&file)==1&&
        allocate_pcm(clip,info->rate,info->channels,ov_pcm_total(&file,0));
    if(ok){
        size_t bytes=(size_t)clip->frames*clip->channels*2,pos=0;
        int section=0;
        while(pos<bytes){
            if(watch_poll()){ok=false;break;}
            long n=ov_read(&file,(char*)clip->pcm+pos,(int)(bytes-pos),0,2,1,&section);
            if(n<=0||section!=0){ok=false;break;}
            pos+=(size_t)n;
        }
        char tail[8];
        if(ok&&ov_read(&file,tail,sizeof tail,0,2,1,&section)!=0) ok=false;
    }
    ov_clear(&file);
    return ok;
}

// phase is the source position in units of 1/RATE sample. Each voice has
// an independent playhead, including repeated plays of the same slot.
static int sample(const Clip *c,unsigned frame,unsigned channel,unsigned fraction){
    unsigned i=frame*c->channels+(c->channels==1?0:channel);
    int a=c->pcm[i],b=frame+1<c->frames?c->pcm[i+c->channels]:a;
    return a+(int)(((int64_t)(b-a)*fraction)/RATE);
}
// Linear below -6 dBFS, unit slope at the knee, asymptote below full scale.
// Use this both before storing a MIDI clip and after adding the SFX bus.
static int16_t limit_pcm(int n){
    int excess=abs(n)-16384;
    if(excess<=0) return (int16_t)n;
    int peak=16384+(int)((int64_t)excess*13616/(13616+excess));
    return (int16_t)(n<0?-peak:peak);
}

// Fade either edge without extending the clip or altering the loop clock.
static void taper(Clip *c){
    unsigned count=c->rate/200;
    if(count>c->frames/2) count=c->frames/2;
    for(unsigned i=0;i<count;i++) for(unsigned j=0;j<c->channels;j++){
        unsigned a=i*c->channels+j,b=(c->frames-1-i)*c->channels+j;
        c->pcm[a]=(int16_t)(c->pcm[a]*(int)i/(int)count);
        c->pcm[b]=(int16_t)(c->pcm[b]*(int)i/(int)count);
    }
}
#include "midi.h"

static Voice music;
static int music_volume=100,sfx_volume=100;
static int music_gain=20000,sfx_gain=20000;

// A full-scale bus change takes 200 output samples. Keep advancing muted voices.
static int slew(int gain,int target){
    int delta=target*200-gain;
    return gain+(delta>100?100:delta < -100?-100:delta);
}
static int scale_gain(int value,int gain){
    return (int)((int64_t)value*gain/20000);
}

// Copy a short release before a clip can be freed. No stale slot pointers.
enum { RELEASE=200 };
static int tails[2][RELEASE][2];
static unsigned cursor;
static void release_voice(Voice *v,bool background){
    if(!v->used||v->slot<0) return;
    if(!v->phase){v->used=0;return;}
    Clip *c=&clips[v->slot];
    uint64_t phase=v->phase;
    int volume=background?100:(int)v->volume;
    for(int i=0;i<RELEASE&&phase<(uint64_t)c->frames*RATE;i++,phase+=c->rate){
        for(int ch=0;ch<2;ch++){
            int value=sample(c,(unsigned)(phase/RATE),ch,(unsigned)(phase%RATE));
            tails[background][(cursor+i)%RELEASE][ch]+=value*volume*(RELEASE-i)/(100*RELEASE);
        }
    }
    v->used=0;
}

static void mix(int16_t *out,unsigned frames){
    for(unsigned i=0;i<frames;i++){
        int left=tails[0][cursor][0],right=tails[0][cursor][1];
        for(int j=0;j<VOICES;j++){
            Voice *v=&voices[j];
            if(!v->used) continue;
            if(v->slot<0){
                int level=(2*abs((int)v->phase-RATE/2)-RATE/2)/3;
                unsigned ramp=v->length-v->elapsed-1;
                if(v->elapsed<ramp) ramp=v->elapsed;
                if(ramp<176) level=level*(int)ramp/176;
                left+=level;right+=level;
                v->phase=(v->phase+v->hz)%RATE;
                if(++v->elapsed==v->length) v->used=0;
            }else{
                Clip *c=&clips[v->slot];
                unsigned frame=(unsigned)(v->phase/RATE),fraction=(unsigned)(v->phase%RATE);
                left+=sample(c,frame,0,fraction)*(int)v->volume/100;
                right+=sample(c,frame,1,fraction)*(int)v->volume/100;
                v->phase+=c->rate;
                if(v->phase>=(uint64_t)c->frames*RATE) v->used=0;
            }
        }
        music_gain=slew(music_gain,music_volume);
        sfx_gain=slew(sfx_gain,sfx_volume);
        left=scale_gain(left,sfx_gain);
        right=scale_gain(right,sfx_gain);
        left+=scale_gain(tails[1][cursor][0],music_gain);
        right+=scale_gain(tails[1][cursor][1],music_gain);
        for(int bus=0;bus<2;bus++) tails[bus][cursor][0]=tails[bus][cursor][1]=0;
        cursor=(cursor+1)%RELEASE;
        if(music.used){
            Clip *c=&clips[music.slot];
            unsigned frame=(unsigned)(music.phase/RATE),fraction=(unsigned)(music.phase%RATE);
            left+=scale_gain(sample(c,frame,0,fraction),music_gain);
            right+=scale_gain(sample(c,frame,1,fraction),music_gain);
            music.phase=(music.phase+c->rate)%((uint64_t)c->frames*RATE);
        }
        out[2*i]=limit_pcm(left);
        out[2*i+1]=limit_pcm(right);
    }
}
static void render(int16_t *out){
    AcquireSRWLockExclusive(&lock);
    mix(out,BLOCK);
    ReleaseSRWLockExclusive(&lock);
}

// Six 10 ms output buffers. Only this worker interacts with the device.
// With no audio endpoint, advance the same mixer clock silently.
static DWORD WINAPI audio_worker(void *arg){
    (void)arg;
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,2,RATE,RATE*4,4,16,0};
    HWAVEOUT device=NULL;
    HANDLE ready=CreateEventW(NULL,FALSE,FALSE,NULL);
    int16_t blocks[BUFFERS][BLOCK*2];
    WAVEHDR headers[BUFFERS]={0};
    unsigned prepared=0;
    if(ready&&waveOutOpen(&device,WAVE_MAPPER,&fmt,(DWORD_PTR)ready,0,CALLBACK_EVENT)==MMSYSERR_NOERROR){
        for(;prepared<BUFFERS;prepared++){
            WAVEHDR *h=&headers[prepared];
            h->lpData=(LPSTR)blocks[prepared];
            h->dwBufferLength=sizeof blocks[0];
            if(waveOutPrepareHeader(device,h,sizeof *h)!=MMSYSERR_NOERROR) break;
        }
        HANDLE events[]={shutdown_event,ready};
        // Prime the queue before playback so the first block cannot run dry.
        bool priming=waveOutPause(device)==MMSYSERR_NOERROR;
        unsigned next=0;
        while(prepared==BUFFERS&&WaitForSingleObject(shutdown_event,0)==WAIT_TIMEOUT){
            WAVEHDR *h=&headers[next];
            if(h->dwFlags&WHDR_INQUEUE){
                if(WaitForMultipleObjects(2,events,FALSE,500)!=WAIT_OBJECT_0+1) break;
                continue;
            }
            if(InterlockedCompareExchange(&audio_paused,0,0)) memset(blocks[next],0,sizeof blocks[0]);
            else render(blocks[next]);
            if(waveOutWrite(device,h,sizeof *h)!=MMSYSERR_NOERROR) break;
            next=(next+1)%BUFFERS;
            if(priming&&!next){
                if(waveOutRestart(device)!=MMSYSERR_NOERROR) break;
                priming=false;
            }
        }
        waveOutReset(device);
        for(unsigned i=0;i<prepared;i++) waveOutUnprepareHeader(device,&headers[i],sizeof headers[i]);
        waveOutClose(device);
    }
    if(ready) CloseHandle(ready);
    while(WaitForSingleObject(shutdown_event,10)==WAIT_TIMEOUT) render(blocks[0]);
    return 0;
}

static bool start_worker(void){
    if(thread) return true;
    shutdown_event=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!shutdown_event) return false;
    thread=CreateThread(NULL,0,audio_worker,NULL,0,NULL);
    if(!thread){CloseHandle(shutdown_event);shutdown_event=NULL;}
    return thread!=NULL;
}
static bool enqueue(Voice v){
    if(v.slot>=0&&!clips[v.slot].pcm) return false;
    for(int i=0;i<VOICES;i++){
        if(!voices[i].used){voices[i]=v;return true;}
    }
    return false;
}
static bool play(Voice v){
    if(!start_worker()) return false;
    AcquireSRWLockExclusive(&lock);
    bool ok=enqueue(v);
    ReleaseSRWLockExclusive(&lock);
    return ok;
}
bool win_tone(int hz,int ms){
    if(hz<40||hz>4000||ms<1||ms>1000) return false;
    return play((Voice){.used=1,.slot=-1,.hz=hz,.length=(RATE*ms+500)/1000});
}
bool win_play(int slot,int volume){
    if(slot<0||slot>=SLOTS||volume<0||volume>100) return false;
    return play((Voice){.used=1,.slot=slot,.volume=volume});
}
static bool loop_slot(int slot){
    if(slot<0||slot>=SLOTS||!clips[slot].pcm) return false;
    release_voice(&music,true);
    music=(Voice){.used=1,.slot=slot};
    return true;
}
bool win_loop(int slot){
    if(!start_worker()) return false;
    AcquireSRWLockExclusive(&lock);
    bool ok=loop_slot(slot);
    ReleaseSRWLockExclusive(&lock);
    return ok;
}
bool win_stop_music(void){
    AcquireSRWLockExclusive(&lock);
    release_voice(&music,true);
    ReleaseSRWLockExclusive(&lock);
    return true;
}
bool win_volume(bool background,int percent){
    if(percent<0||percent>100) return false;
    AcquireSRWLockExclusive(&lock);
    if(background) music_volume=percent;
    else sfx_volume=percent;
    ReleaseSRWLockExclusive(&lock);
    return true;
}
static void silence(int slot){
    if(music.slot==slot) release_voice(&music,true);
    for(int i=0;i<VOICES;i++) if(voices[i].slot==slot) release_voice(&voices[i],false);
}
bool win_stop(int slot,bool unload){
    if(slot<0||slot>=SLOTS) return false;
    AcquireSRWLockExclusive(&lock);
    int16_t *ptr=clips[slot].pcm;
    silence(slot);
    if(unload) clips[slot]=(Clip){0};
    ReleaseSRWLockExclusive(&lock);
    if(!ptr) return false;
    if(unload) free(ptr);
    return true;
}
bool win_load(int slot,const unsigned char *p,size_t size){
    if(slot<0||slot>=SLOTS||size<12||size>LIMIT_PCM||!p) return false;
    Clip clip={0};
    bool ok=(!memcmp(p,"RIFF",4)&&decode_wav(&clip,p,size))||
            (!memcmp(p,"MThd",4)&&decode_midi(&clip,p,size))||
            (!memcmp(p,"OggS",4)&&decode_vorbis(&clip,p,size));
    if(!ok){free(clip.pcm);return false;}
    taper(&clip);
    AcquireSRWLockExclusive(&lock);
    int16_t *old=clips[slot].pcm; // safe to free after swapping
    silence(slot);
    clips[slot]=clip;
    ReleaseSRWLockExclusive(&lock);
    free(old);
    return true;
}
void win_audio_close(void){
    if(thread){
        SetEvent(shutdown_event);
        WaitForSingleObject(thread,INFINITE);
        CloseHandle(thread);CloseHandle(shutdown_event);
        thread=shutdown_event=NULL;
    }
    music=(Voice){0};
    music_volume=sfx_volume=100;
    music_gain=sfx_gain=20000;
    memset(voices,0,sizeof voices);
    memset(tails,0,sizeof tails);
    for(int i=0;i<SLOTS;i++){free(clips[i].pcm);clips[i]=(Clip){0};}
}

#ifdef SUNLESS_ENGINE_TEST
// Before starting the device, compare actual decoded samples against the
// sum of isolated renders. No sound card or wall-clock timing is required.
static bool test_gm(void){
    // Exercise the file parser and synthesis together, including key-up.
    unsigned char smf[]={'M','T','h','d',0,0,0,6,0,0,0,1,0,96,
        'M','T','r','k',0,0,0,15,0,0xc0,0,0,0x90,60,104,24,0x80,60,0,72,255,47,0};
    static int16_t pcm[128+47][4096];
    for(int id=0;id<175;id++){
        if(id<128) smf[24]=(unsigned char)id;
        else{
            smf[23]=0xc9;smf[26]=0x99;smf[30]=0x89;
            smf[27]=smf[31]=(unsigned char)(35+id-128);
        }
        if(!win_load(3,smf,sizeof smf)||clips[3].frames!=11025) return false;
        memcpy(pcm[id],clips[3].pcm,sizeof pcm[id]);
        int peak=0;
        for(int i=0;i<4096;i++) if(abs(pcm[id][i])>peak) peak=abs(pcm[id][i]);
        if(peak<100) return false;
        for(int j=0;j<id;j++) if(!memcmp(pcm[j],pcm[id],sizeof pcm[id])) return false;
    }
    // A program change on channel 10 must not change its triangle.
    smf[24]=0;
    if(!win_load(3,smf,sizeof smf)||memcmp(pcm[174],clips[3].pcm,sizeof pcm[174])) return false;
    if(!win_stop(3,true)) return false;

    Synth s={0};
    init_synth(&s);
    midi_message(&s,0xc1,40,0);
    midi_message(&s,0x91,60,96);
    midi_message(&s,0xc1,73,0);
    midi_message(&s,0x91,64,96);
    midi_message(&s,0x90,47,96);
    if(s.notes[0].patch!=programs+40||s.notes[1].patch!=programs+73||
       s.notes[2].patch!=programs) return false;
    midi_message(&s,0x99,34,90);
    midi_message(&s,0x99,82,90);
    if(s.notes[3].velocity) return false;
    midi_message(&s,0x99,46,99);
    midi_message(&s,0x89,46,0);
    midi_message(&s,0x99,36,110);
    synthesize(&s,pcm[0],0,1024);
    if(!s.notes[3].velocity||s.notes[3].release) return false;
    midi_message(&s,0x99,42,99);
    if(s.notes[3].key!=42||s.notes[4].key!=36) return false;
    synthesize(&s,pcm[0],0,2048);
    if(s.notes[3].velocity||!s.notes[4].velocity) return false;
    midi_message(&s,0xb9,120,0);
    return !s.notes[4].velocity&&s.notes[0].velocity;
}

static bool test_music(void){
    // 4 beats at 500 ms followed by 4 at 400 ms, sampled at 22050 Hz.
    if(clips[2].frames!=79380||clips[2].rate!=22050||!loop_slot(2)) return false;
    int16_t m[BLOCK*2],fx[BLOCK*2],out[BLOCK*2];
    mix(m,BLOCK);
    for(int i=1;i<360;i++) mix(out,BLOCK);
    if(music.phase||!music.used||loop_slot(7)) return false;
    mix(out,BLOCK);
    if(memcmp(m,out,sizeof m)||!win_stop_music()) return false;
    mix(out,BLOCK); // drain StopMusic release
    Voice a={.used=1,.slot=0,.volume=100};
    if(!enqueue(a)) return false;
    mix(fx,BLOCK);
    silence(0);
    int audible=0;
    for(int pass=0;pass<3;pass++){
        int bg=pass==0?0:60,effect=pass==1?0:25;
        if(!win_volume(true,bg)||!win_volume(false,effect)||
           win_volume(true,-1)||win_volume(false,101)) return false;
        mix(out,BLOCK); // settle the gain ramp before comparing isolated buses
        if(!loop_slot(2)||!enqueue(a)) return false;
        mix(out,BLOCK);
        for(int i=0;i<2*BLOCK;i++){
            if(m[i]) audible++;
            if(out[i]!=m[i]*bg/100+fx[i]*effect/100) return false;
        }
        if(!music.phase||!win_stop_music()||!voices[0].used) return false;
        silence(0);
    }
    if(!audible||!win_volume(true,100)||!win_volume(false,100)||!loop_slot(2)) return false;
    mix(out,BLOCK);
    for(int i=0;i<VOICES;i++) if(!enqueue(a)) return false;
    if(enqueue(a)||!music.used||!win_stop(2,true)||music.used) return false;
    silence(0);
    unsigned char smf[]={'M','T','h','d',0,0,0,6,0,0,0,1,0,96,
                         'M','T','r','k',0,0,0,11,0,144,69,100,96,69,0,0,255,47,0};
    if(!win_load(2,smf,sizeof smf)||clips[2].frames!=11025) return false;
    smf[23]=65; // running status before the first channel message
    if(win_load(2,smf,sizeof smf)||!loop_slot(2)) return false;
    smf[23]=144;
    memset(smf+22,128,4); // unterminated VLQ
    if(win_load(2,smf,sizeof smf)||!music.used) return false;
    return win_stop(2,true)&&!music.used;
}

static bool test_headroom(void){
    Clip *song=&clips[4];
    if(song->frames!=64*MIDI_RATE||song->rate!=MIDI_RATE||
       song->pcm[0]||song->pcm[song->frames-1]||!loop_slot(4)) return false;
    int16_t block[BLOCK*2];
    int peak=0;
    for(int j=0;j<VOICES;j++)
        if(!enqueue((Voice){.used=1,.slot=-1,.hz=440,.length=4410})) return false;
    for(int k=0;k<10;k++){
        mix(block,BLOCK);
        for(int i=0;i<BLOCK;i++){
            int value=abs(block[i*2]);
            if(value>peak) peak=value;
        }
    }
    if(peak<=16384||peak>=30000||!win_volume(true,0)) return false;
    mix(block,1);
    if(music_gain!=19900) return false;
    mix(block,BLOCK);
    if(music_gain||block[BLOCK*2-1]||!win_volume(true,100)) return false;
    mix(block,BLOCK);
    if(!win_stop(4,true)) return false;
    mix(block,BLOCK);
    if(block[BLOCK*2-1]) return false;
    Synth s={0};
    init_synth(&s);
    for(int j=0;j<NOTES;j++) midi_message(&s,0x90,60,127);
    synthesize(&s,block,0,BLOCK);
    int chord_peak=0;
    for(int i=0;i<BLOCK;i++) if(abs(block[i])>chord_peak) chord_peak=abs(block[i]);
    if(chord_peak<=16384||chord_peak>=30000) return false;
    int last=block[BLOCK-1];
    midi_message(&s,0xb0,120,0);
    synthesize(&s,block,0,BLOCK);
    if(!last||block[0]!=last||abs(block[BLOCK-1])>200) return false;
    printf("Ember Vale: 64 s, 8 SFX + MIDI peak %d, 24-note peak %d, gain ramps and release OK\n",peak,chord_peak);
    return true;
}

bool win_audio_test(void){
    if(thread||!test_headroom()) return false;
    if(!test_gm()){puts("GM instruments failed");return false;}
    if(!test_music()){puts("Loop or bus isolation failed");return false;}
    if(clips[0].rate!=16000||clips[0].channels!=1||clips[0].frames!=5760||
       clips[1].rate!=22050||clips[1].channels!=2||clips[1].frames!=11025) return false;
    int16_t wav[BLOCK*2],ogg[BLOCK*2],both[BLOCK*2];
    mix(both,BLOCK); // drain the final MIDI stop before isolating WAV
    Voice a={.used=1,.slot=0,.volume=100},b={.used=1,.slot=1,.volume=65};
    if(!enqueue(a)) return false;
    mix(wav,BLOCK);silence(0);mix(both,BLOCK); // release before isolating Ogg
    if(!enqueue(b)) return false;
    mix(ogg,BLOCK);silence(1);mix(both,BLOCK);
    if(!enqueue(a)||!enqueue(b)) return false;
    mix(both,BLOCK);
    int overlap=0;
    for(int i=0;i<2*BLOCK;i++){
        if(wav[i]&&ogg[i]) overlap++;
        if(both[i]!=limit_pcm(wav[i]+ogg[i])){
            printf("Bus overlap mismatch at %d: %d + %d -> %d\n",i,wav[i],ogg[i],both[i]);
            return false;
        }
    }
    if(overlap<200||!win_stop(0,false)||!voices[1].used) return false;
    silence(1);
    mix(both,BLOCK);
    for(int i=0;i<VOICES;i++) if(!enqueue(a)) return false;
    if(enqueue(b)||limit_pcm(40000)>=30000||limit_pcm(-40000)!=-limit_pcm(40000)) return false;
    if(!win_stop(0,true)||enqueue(a)||!win_stop(1,true)) return false;
    if(!enqueue((Voice){.used=1,.slot=-1,.hz=400,.length=4410})) return false;
    int falling=0,last=0;
    for(int j=0;j<10;j++){
        mix(both,BLOCK);
        for(int i=0;i<BLOCK;i++){
            if(last>=0&&both[2*i]<0) falling++;
            last=both[2*i];
        }
    }
    return falling==40&&!voices[0].used&&last==0;
}
#endif
#endif
