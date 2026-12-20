#include "sun.h"
#include <openssl/sha.h>
char src[BYTES+1],snapshot[65];
int size;

bool load(const char *file){
    FILE *f=fopen(file,"rb");
    if(!f) return false;
    size=(int)fread(src,1,sizeof src,f);
    bool ok=!ferror(f) && size<=BYTES;
    fclose(f);
    if(!ok) return false;
    unsigned char hash[SHA256_DIGEST_LENGTH];
    if(!SHA256((unsigned char*)src,(size_t)size,hash)) return false;
    for(int i=0;i<32;i++) snprintf(snapshot+2*i,3,"%02x",hash[i]);
    return true;
}
