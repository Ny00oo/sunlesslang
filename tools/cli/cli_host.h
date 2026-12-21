#ifndef SUNLESS_CLI_HOST_H
#define SUNLESS_CLI_HOST_H
#include <stdbool.h>
#include <stddef.h>
typedef struct {
    void *saved_read,*saved_write;
    char *src,*dst,*module;
} CliWork;
bool cli_start(CliWork *work);
bool cli_grant_compiler(CliWork *work);
bool cli_grant_destination(void);
bool cli_finish(CliWork *work);
const unsigned char *cli_driver(size_t *length);
#endif
