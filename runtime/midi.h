// Private SMF decoder for winaudio.c. Two passes use the same event clock:
// validate and measure first, then render into one bounded mono clip.
#ifndef SUNLESS_MIDI_H
#define SUNLESS_MIDI_H
#include <math.h>

enum { MIDI_RATE=22050, TRACKS=32, NOTES=16, EVENT_LIMIT=65536 };
typedef struct {
    const unsigned char *p,*end;
    uint64_t tick;
    unsigned status;
} MidiTrack;
typedef struct {
    unsigned channel,key,velocity,wave,age,release;
    uint32_t phase,step;
    bool held;
} Note;
typedef struct {
    Note notes[NOTES];
    unsigned volume[16],program[16],pedal[16];
    uint32_t steps[128];
    int sine[1024];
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

static void midi_message(Synth *s,unsigned status,unsigned a,unsigned b){
    unsigned ch=status&15,cmd=status>>4;
    if(cmd==12) s->program[ch]=a;
    if(cmd==11&&a==7) s->volume[ch]=b;
    if(cmd==11&&a==64) s->pedal[ch]=b>=64;
    if(cmd==9&&b){
        Note *n=s->notes;
        for(int i=0;i<NOTES;i++){
            Note *v=&s->notes[i];
            if(!v->velocity){n=v;break;}
            if(v->age>n->age) n=v;
        }
        *n=(Note){.channel=ch,.key=a,.velocity=b,.step=s->steps[a],
                  .wave=(s->program[ch]/8)%3,.held=true};
        return;
    }
    for(int i=0;i<NOTES;i++){
        Note *n=&s->notes[i];
        if(!n->velocity||n->channel!=ch) continue;
        if(cmd==11&&a==120) n->velocity=0;
        if(((cmd==8||cmd==9)&&n->key==a)||(cmd==11&&a==123)) n->held=false;
        if(!n->held&&!s->pedal[ch]&&!n->release) n->release=220;
    }
}

static void synthesize(Synth *s,int16_t *pcm,unsigned start,unsigned end){
    for(unsigned i=start;i<end;i++){
        int sum=0;
        for(int j=0;j<NOTES;j++){
            Note *n=&s->notes[j];
            if(!n->velocity) continue;
            unsigned p=n->phase>>22;
            int value=s->sine[p];
            if(n->wave==1) value=(3*value+s->sine[(2*p)&1023])/4;
            if(n->wave==2) value=(3*value+s->sine[(3*p)&1023])/4;
            int gain=(int)(n->velocity*s->volume[n->channel]);
            if(n->age<110) gain= gain*(int)n->age/110;
            if(n->release){
                gain=gain*(int)n->release/220;
                if(!--n->release) n->velocity=0;
            }
            sum+=value*gain/(127*127);
            n->phase+=n->step;
            n->age++;
        }
        pcm[i]=saturate(sum);
    }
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
        if(s) synthesize(s,clip->pcm,frames,next);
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
    for(int i=0;i<16;i++) s.volume[i]=100;
    for(int i=0;i<128;i++){
        double hz=440.0*pow(2.0,(i-69)/12.0);
        s.steps[i]=(uint32_t)(uint64_t)(hz*4294967296.0/MIDI_RATE+0.5);
    }
    for(int i=0;i<1024;i++) s.sine[i]=(int)(6500*sin(6.283185307179586*i/1024));
    return midi_pass(p,size,clip,&s);
}
#endif
