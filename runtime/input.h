#ifndef SUNLESS_INPUT_H
#define SUNLESS_INPUT_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { INPUT_CODES=336, INPUT_ACTIONS=64, INPUT_SLOTS=4, INPUT_TEXT=128 };
typedef struct {
    bool held[INPUT_CODES],pressed[INPUT_CODES],released[INPUT_CODES];
    unsigned short binding[INPUT_ACTIONS][INPUT_SLOTS];
    bool started[INPUT_ACTIONS],ended[INPUT_ACTIONS];
    bool connected[4],overflow;
    int axis[4][6],wheel,text[INPUT_TEXT],count,high;
} InputState;

static inline bool input_valid(int code){
    return (code>=1&&code<=258)||(code>=272&&code<INPUT_CODES);
}

static inline bool input_action(const InputState *in,int action){
    if((unsigned)action>=INPUT_ACTIONS) return false;
    for(int j=0;j<INPUT_SLOTS;j++)
        if(in->held[in->binding[action][j]]) return true;
    return false;
}

static inline bool input_bind(InputState *in,int action,int slot,int code){
    if((unsigned)action>=INPUT_ACTIONS||(unsigned)slot>=INPUT_SLOTS||
       (code!=0&&!input_valid(code))) return false;
    in->binding[action][slot]=(unsigned short)code;
    return true;
}

static inline void input_begin(InputState *in){
    memset(in->pressed,0,sizeof in->pressed);
    memset(in->released,0,sizeof in->released);
    memset(in->started,0,sizeof in->started);
    memset(in->ended,0,sizeof in->ended);
    in->wheel=in->count=0;
    in->overflow=false;
}

static inline void input_button(InputState *in,int code,bool down){
    if(!input_valid(code)||down==in->held[code]) return;
    (down?in->pressed:in->released)[code]=true;
    for(int a=0;a<INPUT_ACTIONS;a++){
        bool bound=false,other=false;
        for(int j=0;j<INPUT_SLOTS;j++){
            int k=in->binding[a][j];
            if(k==code) bound=true;
            else if(in->held[k]) other=true;
        }
        if(bound&&!other) (down?in->started:in->ended)[a]=true;
    }
    in->held[code]=down;
}

static inline void input_blur(InputState *in){
    input_begin(in);
    for(int k=1;k<INPUT_CODES;k++) input_button(in,k,false);
    memset(in->connected,0,sizeof in->connected);
    memset(in->axis,0,sizeof in->axis);
    in->high=0;
}

static inline void input_scalar(InputState *in,int cp){
    if(cp<32||cp==127) return;
    if(in->count==INPUT_TEXT){in->overflow=true;return;}
    in->text[in->count++]=(cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))?0xfffd:cp;
}

static inline void input_utf16(InputState *in,uint16_t u){
    if(in->high){
        int hi=in->high;
        in->high=0;
        if(u>=0xdc00&&u<=0xdfff){
            input_scalar(in,0x10000+((hi-0xd800)<<10)+u-0xdc00);
            return;
        }
        input_scalar(in,0xfffd);
    }
    if(u>=0xd800&&u<=0xdbff) in->high=u;
    else input_scalar(in,u);
}

static inline void input_pad(InputState *in,int pad,bool online,unsigned buttons,const int axes[6]){
    if((unsigned)pad>=4) return;
    in->connected[pad]=online;
    for(int j=0;j<6;j++){
        int n=online?axes[j]:0;
        int dead=j<4?8000:30,limit=j<4?32767:255;
        if(n < -limit) n=-limit;
        if(n > limit) n=limit;
        int magnitude=n<0?-n:n;
        int scaled=magnitude<=dead?0:(magnitude-dead)*1000/(limit-dead);
        in->axis[pad][j]=n<0?-scaled:scaled;
    }
    for(int j=0;j<16;j++) input_button(in,272+16*pad+j,online&&(buttons&(1u<<j)));
}
#endif
