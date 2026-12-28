#ifndef SUNLESS_SAVE_H
#define SUNLESS_SAVE_H
#include <stddef.h>
#include <stdint.h>

enum { SAVE_HEADER = 60, SAVE_MAX = 8 * 1024 * 1024 };
typedef struct { const uint8_t *data; size_t size; } SaveBytes;
typedef struct { uint8_t app[32]; size_t quota; } SaveScope;
typedef struct { SaveBytes payload; uint64_t generation; uint32_t schema; } SaveView;
typedef enum { SAVE_OK, SAVE_INVALID, SAVE_LIMIT, SAVE_FOREIGN, SAVE_VERSION, SAVE_CONFLICT, SAVE_CANCELLED } SaveResult;

/* Trusted host supplies the opaque app key. Output and input must not overlap. */
SaveResult save_encode(const SaveScope *scope, SaveView value, uint8_t *out, size_t capacity);
/* Return a borrowed view into the selected buffer. On failure the view is cleared. */
SaveResult save_select(const SaveScope *scope, SaveBytes a, SaveBytes b, SaveView *out);
#endif
