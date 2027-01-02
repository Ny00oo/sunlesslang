#ifndef SUNLESS_RESOURCES_H
#define SUNLESS_RESOURCES_H
#include "values.h"
#include "raster3d.h"
const char *animation_probe(const char *src,size_t len,int info[6],size_t *offset);
bool resource_draw(Raster3D *target,const Value *commands,int count);

// Only the active VM thread owns these handles. A yield retains the table.
int resource_call(ApiId id,const Value *args);
void resource_clear(void);
#endif
