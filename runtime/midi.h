// Private SMF decoder for winaudio.c. Two passes use the same event clock:
// validate and measure first, then render into one bounded mono clip.
#ifndef SUNLESS_MIDI_H
#define SUNLESS_MIDI_H
#include <math.h>
#include "gm_bank.h"

enum { MIDI_RATE=22050, TRACKS=32, NOTES=24, DRUM_CHANNEL=9, EVENT_LIMIT=65536 };
typedef struct {
    const unsigned char *p,*end;
    uint64_t tick;
    unsigned status;
} MidiTrack;
typedef struct {
    unsigned channel,key,velocity,age,release,tail;
    const Patch *patch;
    const Drum *drum;
    uint32_t phase,step,partial,partial_step,seed;
    int previous,last,gain;
    bool held;
} Note;
typedef struct {
    Note notes[NOTES];
    int residual;
    unsigned volume[16],program[16],pedal[16];
    uint32_t steps[128];
    int16_t wave[WaveCount][1024];
} Synth;

static unsigned be16(const unsigned char *p){return 256u*p[0]+p[1];}
static unsigned be32(const unsigned char *p){return 65536u*be16(p)+be16(p+2);}

static bool variable(MidiTrack *t,unsigned *value){
    *value=0;
    for(int i=0;i<4&&t->p<t->end;i++){
        unsigned b=*t->p++;
        *value=(*value<<7)|(b&127);
        if(!(b&128)) return true;
    }
    return false;
}

static unsigned samples_ms(unsigned ms){return (ms*MIDI_RATE+500)/1000;}
static uint32_t phase_step(double hz){
    return (uint32_t)(uint64_t)(hz*4294967296.0/MIDI_RATE+0.5);
}
static void init_synth(Synth *s){
    for(int i=0;i<16;i++) s->volume[i]=100;
    for(int i=0;i<128;i++) s->steps[i]=phase_step(440.0*pow(2.0,(i-69)/12.0));
    // Harmonic weights for the periodic component of each patch.
    static const int weights[WaveCount][8]={
        {100},{86,0,-10,0,4},{57,23,11,5,3,1},{45,27,0,18,0,0,0,10},
        {49,9,23,3,11,0,5},{38,19,13,10,8,6,4,2},{61,0,20,0,12,0,7},
        {32,28,21,11,5,3},{66,0,4,17,0,0,13}
    };
    for(int i=0;i<1024;i++){
        for(int w=0;w<WaveCount;w++){
            double value=0;
            for(int j=0;j<8;j++) if(weights[w][j])
                value+=weights[w][j]*sin(6.283185307179586*(j+1)*i/1024);
            s->wave[w][i]=(int16_t)(65*value);
        }
    }
}

// Preserve the last contribution of a stolen voice or a choked drum.
// The residual decays independently, even if its slot is immediately reused.
static void cut_note(Synth *s,Note *n){
    if(n->velocity) s->residual+=n->last;
    n->velocity=0;
}

static void note_on(Synth *s,unsigned ch,unsigned key,unsigned velocity){
    const Drum *d=NULL;
    if(ch==DRUM_CHANNEL){
        if(key<35||key>81) return;
        d=&kit[key-35];
        if(d->group) for(int i=0;i<NOTES;i++){
            Note *v=&s->notes[i];
            if(v->drum&&v->drum->group==d->group) cut_note(s,v);
        }
    }
    Note *n=s->notes;
    for(int i=0;i<NOTES;i++){
        Note *v=&s->notes[i];
        if(!v->velocity){n=v;break;}
        if(v->age>n->age) n=v;
    }
    cut_note(s,n);
    *n=(Note){.gain=(int)s->volume[ch],.channel=ch,.key=key,.velocity=velocity,.held=true,
              .seed=0x9e3779b9u*(key+1),.drum=d};
    if(d){
        n->step=phase_step(d->hz);
        n->partial_step=phase_step(d->hz*1.482);
        n->tail=samples_ms(d->duration_ms);
    }else{
        n->patch=&programs[s->program[ch]];
        n->step=s->steps[key];
        n->partial_step=(uint32_t)((uint64_t)n->step*n->patch->partial_ratio/100);
        n->tail=samples_ms(n->patch->release_ms);
    }
}

static void midi_message(Synth *s,unsigned status,unsigned a,unsigned b){
    unsigned ch=status&15,cmd=status>>4;
    if(cmd==12&&ch!=DRUM_CHANNEL) s->program[ch]=a;
    if(cmd==11&&a==7) s->volume[ch]=b;
    if(cmd==11&&a==64) s->pedal[ch]=b>=64;
    if(cmd==9&&b){note_on(s,ch,a,b);return;}
    for(int i=0;i<NOTES;i++){
        Note *n=&s->notes[i];
        if(!n->velocity||n->channel!=ch) continue;
        if(cmd==11&&a==120) cut_note(s,n);
        if(n->drum) continue; // One-shot notes ignore key-up and pedal.
        if(((cmd==8||cmd==9)&&n->key==a)||(cmd==11&&a==123)) n->held=false;
        if(!n->held&&!s->pedal[ch]&&!n->release) n->release=n->tail;
    }
}

static int noise_sample(Note *n,bool highpass){
    n->seed=n->seed*1664525u+1013904223u;
    int x=(int)(n->seed>>18)-8192;
    int result=highpass?(x-n->previous)/2:x;
    n->previous=x;
    return result;
}

static int drum_sample(const Synth *s,Note *n){
    const Drum *d=n->drum;
    int wave=s->wave[Sine][n->phase>>22];
    int overtone=s->wave[Sine][n->partial>>22];
    int tone=d->sweep? (4*wave+overtone)/5 : (wave+overtone)/2;
    int noise=noise_sample(n,d->hz>1000);
    int value=(tone*(100-(int)d->noise)+noise*(int)d->noise)/100;
    unsigned ms=n->age*1000/MIDI_RATE;
    if(n->key==39&&ms<36&&ms%12>=6) value/=5; // clap bursts
    if(n->key==58||n->key==73||n->key==74) value=value*(int)(ms%16)/16;
    unsigned drop=samples_ms(50);
    if(n->age<drop)
        n->phase+=(uint32_t)((uint64_t)n->step*d->sweep*(drop-n->age)/(100*drop));
    int left=(int)(n->tail-n->age);
    int level=left*1000/(int)n->tail;
    if(left==1) n->velocity=0;
    if(n->age<22) value=value*(int)n->age/22;
    return value*level/1000*level/1000;
}

static int patch_sample(const Synth *s,Note *n){
    const Patch *p=n->patch;
    int attack=(int)samples_ms(p->attack_ms),decay=(int)samples_ms(p->decay_ms);
    int t=(int)n->age-attack;
    int level=(int)p->sustain*10;
    if(t<0) level=(int)n->age*1000/attack;
    else if(t<decay) level+=(1000-level)*(decay-t)/decay;
    else if(!level) n->velocity=0;
    int body=s->wave[p->wave][n->phase>>22];
    int partial=s->wave[Sine][n->partial>>22];
    int mix=(int)p->partial_mix;
    if(!p->sustain) mix=mix*level/1000;
    int tone=(body*(100-mix)+partial*mix)/100;
    int amount=(int)p->noise;
    int value=(tone*(100-amount)+noise_sample(n,false)*amount)/100;
    if(n->release){
        level=level*(int)n->release/(int)n->tail;
        if(!--n->release) n->velocity=0;
    }
    return value*level/1000;
}

static bool synthesize(Synth *s,int16_t *pcm,unsigned start,unsigned end){
    for(unsigned i=start;i<end;i++){
        if(!(i&1023)&&watch_poll()) return false;
        int sum=s->residual;
        s->residual=s->residual*63/64;
        for(int j=0;j<NOTES;j++){
            Note *n=&s->notes[j];
            if(!n->velocity) continue;
            int target=(int)s->volume[n->channel];
            n->gain+=(target>n->gain)-(target<n->gain);
            int gain=(int)n->velocity*n->gain;
            int value=n->drum?drum_sample(s,n):patch_sample(s,n);
            n->partial+=n->partial_step;
            n->last=value*gain/(127*127);
            sum+=n->last;
            n->phase+=n->step;
            n->age++;
        }
        pcm[i]=limit_pcm(sum);
    }
    return true;
}

static bool midi_pass(const unsigned char *p,size_t size,Clip *clip,Synth *s){
    if(size<14||be32(p+4)!=6) return false;
    unsigned format=be16(p+8),count=be16(p+10),ppqn=be16(p+12);
    if(format>1||!count||count>TRACKS||(!format&&count!=1)||!ppqn||ppqn>=32768) return false;
    MidiTrack tracks[TRACKS];
    size_t pos=14;
    for(unsigned i=0;i<count;i++){
        if(size-pos<8||memcmp(p+pos,"MTrk",4)) return false;
        unsigned len=be32(p+pos+4),delta;
        pos+=8;
        if(len>size-pos) return false;
        tracks[i]=(MidiTrack){.p=p+pos,.end=p+pos+len};
        if(!variable(&tracks[i],&delta)) return false;
        tracks[i].tick=delta;
        pos+=len;
    }
    if(pos!=size) return false;

    unsigned tempo=500000,frames=0;
    uint64_t tick=0,remainder=0,denom=1000000ULL*ppqn;
    for(unsigned events=0;;events++){
        if(!(events&255)&&watch_poll()) return false;
        MidiTrack *t=NULL;
        for(unsigned i=0;i<count;i++)
            if(tracks[i].p&&(!t||tracks[i].tick<t->tick)) t=&tracks[i];
        if(!t) break;
        if(events>=EVENT_LIMIT||t->p==t->end) return false;
        // A delta has at most 28 bits and a tempo at most 24 bits.
        uint64_t elapsed=(t->tick-tick)*tempo;
        if(elapsed>denom*(LIMIT_PCM/2)/MIDI_RATE) return false;
        uint64_t scaled=elapsed*MIDI_RATE+remainder;
        unsigned next=frames+(unsigned)(scaled/denom);
        if(next>LIMIT_PCM/2||(s&&next>clip->frames)) return false;
        remainder=scaled%denom;
        if(s&&!synthesize(s,clip->pcm,frames,next)) return false;
        frames=next;
        tick=t->tick;

        unsigned status=*t->p;
        if(status>=128){
            t->p++;
            t->status=status<240?status:0;
        }else if(!(status=t->status)) return false;
        if(status==255||status==240||status==247){
            if(t->p==t->end) return false;
            unsigned type=status==255?*t->p++:256,len;
            if(!variable(t,&len)||len>(size_t)(t->end-t->p)) return false;
            if(type==47){
                if(len||t->p!=t->end) return false;
                t->p=NULL;
                continue;
            }
            if(type==81){
                if(len!=3) return false;
                tempo=be16(t->p)*256+t->p[2];
                if(!tempo) return false;
            }
            t->p+=len;
        }else{
            unsigned n=(status&224)==192?1:2;
            if(status>=240||(size_t)(t->end-t->p)<n) return false;
            unsigned a=t->p[0],b=n==2?t->p[1]:0;
            if(a>127||b>127) return false;
            if(s) midi_message(s,status,a,b);
            t->p+=n;
        }
        unsigned delta;
        if(!variable(t,&delta)) return false;
        t->tick+=delta;
    }
    return s?frames==clip->frames:allocate_pcm(clip,MIDI_RATE,1,frames);
}

static bool decode_midi(Clip *clip,const unsigned char *p,size_t size){
    if(!midi_pass(p,size,clip,NULL)) return false;
    Synth s={0};
    init_synth(&s);
    return midi_pass(p,size,clip,&s);
}
#endif
