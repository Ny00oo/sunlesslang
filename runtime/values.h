#ifndef VALUES_H
#define VALUES_H
#include "api.h"
typedef struct Object Object;
typedef struct {
    Type type;
    union { uint64_t u; int64_t i; double real; Object *obj; };
} Value;
struct Object {
    size_t refs,bytes;
    int count,tag;
    Value values[];
};
#ifdef SUNLESS_CLI
void cli_phase(const char *name,Object *state,Value result);
void cli_trace_site(const char *name,int line,int col);
void cli_release_map(void);
#endif
// Weak reference to the most recent host error. Never retains guest storage.
extern const Object *last_io_error;
extern char last_io_path[4096];
bool vm_reserve(size_t bytes);
void vm_unreserve(size_t bytes);
int motion_call(ApiId id,const Value *args);
int navigation_call(ApiId id,const Value *args);
void motion_clear(void);
void navigation_clear(void);
int physics_call(ApiId id,const Value *args);
void physics_clear(void);
int parallel_call(ApiId id,const Value *args,uint64_t *steps,uint64_t limit);
void parallel_close(void);
Value hold(Value v);
void drop(Value v);
void clear(Value *v);
void replace(Value *slot,Value v);
bool argument(const char *text,Type type,Value *v);
void display(Value v);
extern const char *value_error;
bool evaluate(int id,Value *stack,int *sp);
void audit(void);
void profile_resources_json(void);
void profile_files_json(void);
bool audio_load(int slot,Value bytes);
int ray_call(const char *op,const Value *args,int count);
bool draw_unit(const HostApi *api,const Value *args);
bool byte_operation(int op,Type result,Value *stack,int *sp);
// Only resize a private, unpublished Bytes object during a file read.
unsigned char *resize_file_bytes(Value *buffer,Type type,size_t length);
typedef struct { bool range; uint64_t offset,count; } FileRead;
int read_asset(const char *name,FileRead request,Type type,Value *out);
#ifdef _WIN32
typedef void *FileHandle;
#else
typedef int FileHandle;
#endif
typedef struct { FileHandle fd; uint64_t size; int64_t sec,nsec; } Reader;
int reader_open(const char *name,Reader *r);
void reader_close(const Reader *r);
int reader_check(const Reader *r);
int reader_at(const Reader *r,uint64_t offset,uint64_t count,Type type,Value *out);
bool reader_call(int op,Value *args,Type result);
void profile_file_reads(void);
int list_directory(const char *path,int (*accept)(void *,const char *),void *context);
bool directory_call(Value *args,Type result);
bool read_file(Value *args,Type result,bool range);
int write_asset(const char *name,const unsigned char *data,size_t size);
bool write_file(Value *args,Type result,bool scores);
bool write_text(Value *slot,Type result);
#endif
