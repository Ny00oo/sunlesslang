#ifndef SUNLESS_WINHOST_H
#define SUNLESS_WINHOST_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
int sunless_main(int argc,char **argv);
FILE *win_module(const char *path,const char *mode);
bool win_sha256(unsigned char *bytes,size_t n,unsigned char *digest);
int win_frame(void);
bool win_down(int key);
bool win_rect(int x,int y,int w,int h,int rgb);
bool win_console(const char *s,size_t n);
void win_close(void *fd);
int win_open(const char *path,void **out);
int win_info(void *fd,uint64_t *size,int64_t *sec,int64_t *nsec);
int win_read(void *fd,unsigned char *buf,size_t n,bool range,uint64_t offset);
int win_write(const char *path,const unsigned char *data,size_t size);
#endif
