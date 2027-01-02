#include "sun.h"

// Compile the same immutable module sources as ordinary dependencies.
// Host declarations are accepted only from embedded adapters.
static const struct { const char *name,*source; } standard_modules[]={
#include "stdlib_sources.h"
};
const char *standard_source(const char *name){
    for(size_t i=0;i<sizeof standard_modules/sizeof standard_modules[0];i++)
        if(!strcmp(name,standard_modules[i].name)) return standard_modules[i].source;
    return NULL;
}
Type io_error_type(void){
    static Type t;
    if(t) return t;
    if(ntypes==MAXTYPE) return Bad;
    t=(Type)ntypes++;
    Data *d=data+t;
    d->record=d->copy=true;
    d->count=d->depth=1;
    strcpy(d->name,"IoError");
    Arm *a=d->arms;
    a->count=1;
    strcpy(a->field[0],"code");
    a->types[0]=Int;
    return t;
}

Type reader_type(void){
    static Type t;
    if(t) return t;
    if(ntypes==MAXTYPE) return Bad;
    t=(Type)ntypes++;
    data[t].reader=true;
    strcpy(data[t].name,"FileReader");
    return t;
}
Type view_type(void){
    static Type t;
    if(t) return t;
    if(ntypes==MAXTYPE) return Bad;
    t=(Type)ntypes++;
    data[t].view=true;
    strcpy(data[t].name,"ByteView");
    return t;
}
Type bytes_type(void){
    static Type t;
    if(t) return t;
    if(ntypes==MAXTYPE) return Bad;
    t=(Type)ntypes++;
    data[t].binary=true;
    strcpy(data[t].name,"Bytes");
    return t;
}
const char *effect_list(unsigned fx){
    static const char *names[]={
        "", "\"console.write\"", "\"fs.read\"", "\"console.write\",\"fs.read\"",
        "\"fs.write\"", "\"console.write\",\"fs.write\"", "\"fs.read\",\"fs.write\"",
        "\"console.write\",\"fs.read\",\"fs.write\""
    };
    return names[fx];
}
