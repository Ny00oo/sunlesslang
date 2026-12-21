#ifndef SUNLESS_PACKER_H
#define SUNLESS_PACKER_H
#include <stdbool.h>
#include <stddef.h>
// Paths have already passed CLI validation. The caller pins the read root
// and a separate, empty write directory for the lifetime of this call.
bool sunless_pack_sources(const char *entry,const char *bundle);
#endif
