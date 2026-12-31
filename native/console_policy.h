#pragma once
#include "boot.h"

/* A reservation is charged in full before dispatch, including on reset. */
enum { ROUND_TICKS=3000, MAX_ROUNDS=4 };
typedef struct { Byte version,profile,rounds,score; } Progress;
static inline bool valid_progress(Progress p,unsigned profile){
    return p.version==1 && p.profile==profile && profile<2 && p.rounds<=MAX_ROUNDS &&
           (p.rounds || !p.score);
}
static inline bool charge(Progress *p,unsigned profile){
    if(!valid_progress(*p,profile) || p->rounds>=MAX_ROUNDS) return false;
    p->rounds++;
    return true;
}
static inline unsigned factor(Progress p){return 2+(p.score*3u+p.profile)%8;}
static inline unsigned digit(unsigned key){return key==11?0:key>=2 && key<=10?key-1:10;}
