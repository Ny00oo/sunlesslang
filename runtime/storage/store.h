#ifndef SUNLESS_STORE_H
#define SUNLESS_STORE_H
#include "save.h"
#include <stdbool.h>

// One pinned application per CLI process. No path supplied by bytecode.
bool store_grant(const char *root,const char *id);
bool store_active(void);
int store_load(const char *slot,uint64_t limit,uint8_t **data,size_t *size);
int store_put(const char *slot,const uint8_t *data,size_t size);

// Backend operations. Missing banks have size zero.
int banks_open(const char *root,const char *directory);
void banks_close(void);
int bank_read(unsigned index,SaveBytes *bytes,size_t *size);
int bank_replace(unsigned index,SaveBytes record);
void store_checkpoint(const char *phase);
#endif
