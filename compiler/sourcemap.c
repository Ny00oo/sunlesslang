#include "vm.h"
#include <openssl/sha.h>

static void hex_digest(const unsigned char *digest){
    for(int i=0;i<SHA256_DIGEST_LENGTH;i++) printf("%02x",digest[i]);
}

// Use exactly the buffers compiled and serialized, without reopening source files.
bool build_map(const char *file){
    unsigned char digest[SHA256_DIGEST_LENGTH],hashes[MODULES][SHA256_DIGEST_LENGTH];
    for(int i=0;i<module_count;i++){
        Module *m=modules+i;
        if(!SHA256((unsigned char*)src+m->offset,(size_t)m->length,hashes[i])) return false;
    }
    if(!save_module_hashed(file,digest)) return false;
    fputs("{\"schema\":\"sunless.sourcemap.v1\",\"module_sha256\":\"",stdout);
    hex_digest(digest);
    printf("\",\"snapshot\":\"%s\",\"sources\":[",snapshot);
    for(int i=0;i<module_count;i++){
        Module *m=modules+i;
        printf("%s{\"module\":\"%s\",\"file\":\"%s\",\"builtin\":%s,\"sha256\":\"",
               i?",":"",m->name,m->path,standard_source(m->name)?"true":"false");
        hex_digest(hashes[i]);
        fputs("\"}",stdout);
    }
    fputs("],\"functions\":[",stdout);
    for(int i=0;i<nfn;i++){
        Function *f=functions+i;
        printf("%s{\"name\":\"%s\",\"source\":%d,\"start\":%d,\"stop\":%d}",
               i?",":"",f->name,file_id[ops[i].name],f->start,f->stop);
    }
    fputs("],\"positions\":[",stdout);
    for(int pc=0;pc<nc;pc++)
        printf("%s[%d,%d]",pc?",":"",code[pc].line,code[pc].col);
    puts("]}");
    return !ferror(stdout)&&fflush(stdout)==0;
}
