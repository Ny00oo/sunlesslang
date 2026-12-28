#include "api.h"
#include "api_table.h"

_Static_assert(WRITE_TEXT==31&&READ_ALL==32&&BYTE_AT==33&&BYTE_U64BE==40&&
               VIEW_OPEN==41&&VIEW_U32BE==45&&READ_RANGE==46&&FILE_OPEN==47&&
               FILE_SIZE==48&&FILE_READ_AT==49&&WRITE_ALL==50,"SLB4 host opcodes");

const char *api_version(void){return SUNLESS_API_VERSION;}

// Canonical decimal triplets only. No signs, whitespace or ambiguous leading zeros.
static bool parse_version(const char *p,unsigned v[3]){
    for(int i=0;i<3;i++){
        if(*p<'0'||*p>'9'||(*p=='0'&&p[1]>='0'&&p[1]<='9')) return false;
        v[i]=0;
        while(*p>='0'&&*p<='9'){
            v[i]=v[i]*10u+(unsigned)(*p++-'0');
            if(v[i]>65535) return false;
        }
        if(i<2&&*p++!='.') return false;
    }
    return !*p;
}

bool api_compatible(const char *required){
    unsigned have[3],need[3];
    return required&&parse_version(api_version(),have)&&parse_version(required,need)&&
           have[0]==need[0]&&(have[1]>need[1]||(have[1]==need[1]&&have[2]>=need[2]));
}

const HostApi *api_find(const char *name){
    size_t lo=0,hi=sizeof api_table/sizeof *api_table;
    while(lo<hi){
        size_t mid=lo+(hi-lo)/2;
        int order=strcmp(name,api_table[mid].name);
        if(!order) return &api_table[mid];
        if(order<0) hi=mid;
        else lo=mid+1;
    }
    return NULL;
}

bool api_signature(const HostApi *api,const Function *f){
    if(!api||f->fx!=api->fx||f->count!=api->count||f->reads!=api->count||
       f->params!=api->count||f->out<Int||f->out>=ntypes||
       strcmp(type_name((Type)f->out),api->result)) return false;
    for(int j=0;j<api->count;j++){
        Type t=(Type)f->types[j];
        if(t<Int||(int)t>=ntypes||strcmp(type_name(t),api->params[j])) return false;
        if(!strcmp(api->params[j],"List<I32>")&&data[t].element!=Int) return false;
        if(!strcmp(api->params[j],"Bytes")&&!data[t].binary) return false;
    }
    return true;
}
