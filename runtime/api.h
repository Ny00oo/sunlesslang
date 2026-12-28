#ifndef SUNLESS_API_H
#define SUNLESS_API_H
#include "vm.h"
#include "api_ids.h"

typedef struct {
    ApiId id;
    const char *name;
    int opcode;
    unsigned fx;
    int count, moves;
    const char *result;
    const char *params[24];
} HostApi;

const HostApi *api_find(const char *name);
bool api_signature(const HostApi *api,const Function *f);
const char *api_version(void);
bool api_compatible(const char *required);
#endif
