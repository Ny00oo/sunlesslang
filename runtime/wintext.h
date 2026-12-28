#ifndef SUNLESS_WINTEXT_H
#define SUNLESS_WINTEXT_H
#include "raster2d.h"
bool win_text_mask(const char *text,int width,int height,TextMask *mask);
void win_text_close(void);
#endif
