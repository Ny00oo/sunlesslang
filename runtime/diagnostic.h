#ifndef SUNLESS_DIAGNOSTIC_H
#define SUNLESS_DIAGNOSTIC_H
#include <stddef.h>
// One command per process. No file is touched until the final exit status is known.
void diag_input(const char *command,const char *path);
void diag_error(const char *category,const char *code,const char *message,const char *hint);
void diag_site(const char *path,int line,int column);
void diag_frame(const char *name,int pc,int line,int column);
void diag_finish(int argc,char **argv,int status);
#ifdef _WIN32
void win_append_log(const char *leaf,const char *record,size_t bytes);
#endif
#endif
