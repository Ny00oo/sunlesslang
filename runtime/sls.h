#ifndef SUNLESS_SLS_H
#define SUNLESS_SLS_H
#include <stddef.h>
#include <stdint.h>

enum {
    SLS_SOURCE_LIMIT = 65536, SLS_SIDE_LIMIT = 1024,
    SLS_OP_LIMIT = 2048, SLS_WORK_LIMIT = 16777216
};

enum { SLS_FRAMES=128 };
typedef struct { uint16_t ms,x,y; } SlsFrame;
typedef struct {
    unsigned count,columns,w,h,duration,loop;
    SlsFrame frames[SLS_FRAMES];
} SlsAtlas;

typedef struct {
    SlsAtlas atlas;
    unsigned stride;
    unsigned width, height, commands, work;
    size_t bytes, error_offset;
    uint8_t *rgba;
    unsigned first_row, end_row;
    int (*cancelled)(void *);
    void *context;
} SlsImage;

/* Immutable byte span. Returns NULL on success, otherwise a static diagnostic.
   Free out->rgba after success. No allocation escapes on failure. */
const char *sls_probe(const char *data, size_t length, SlsImage *out);
const char *sls_decode(const char *data, size_t length, SlsImage *out);
const char *sls_decode_checked(const char *data,size_t length,SlsImage *out,
                               const char *(*poll)(void));
/* Render a validated immutable source into disjoint rows of a full canvas. */
const char *sls_rows(const char *data,size_t len,SlsImage image,unsigned first,unsigned end,
                     int (*cancelled)(void *),void *context);
void sls_over(uint8_t *pixel,const uint8_t color[4]);
#endif
