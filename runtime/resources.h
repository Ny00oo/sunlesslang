#ifndef SUNLESS_RESOURCES_H
#define SUNLESS_RESOURCES_H
#include "values.h"

// Only the active VM thread owns these handles. A yield retains the table.
int resource_call(ApiId id,const Value *args);
void resource_clear(void);
#endif
