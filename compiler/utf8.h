#ifndef SUNLESS_UTF8_H
#define SUNLESS_UTF8_H
// Return the byte width of a valid Unicode scalar, rejecting overlong encodings.
static int width(const char *input,int left){
    const unsigned char *s=(const unsigned char*)input;
    unsigned c=s[0];
    if(c<128) return c?1:0;
    if(c<194 || c>244) return 0;
    int n=c<224?2:c<240?3:4;
    if(n>left) return 0;
    for(int j=1;j<n;j++) if((s[j]&192)!=128) return 0;
    if((c==224 && s[1]<160)||(c==237 && s[1]>=160)||
       (c==240 && s[1]<144)||(c==244 && s[1]>=144)) return 0;
    return n;
}
#endif
