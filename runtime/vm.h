#ifndef VM_H
#define VM_H
#include "sun.h"
#include <stdint.h>
enum { CODEMAX=65536, STACK=1024, FRAMES=128, STEPS=1000000 };
typedef enum {
    ICON, BCON, UCON, LOAD, STORE, ADD, SUB, MUL, DIV, REM, NEG, MIN, MAX,
    EQ, NE, LT, LE, GT, GE, NOT, JZ, JMP, CALL, RET, VALUE, MOVE, CLEAR, ISTAG, UNPACK, TRYOK, TRYERR, WRITE_TEXT, READ_ALL,
    BYTE_AT, BYTE_SLICE, BYTE_U16LE, BYTE_U16BE, BYTE_U32LE, BYTE_U32BE, BYTE_U64LE, BYTE_U64BE,
    VIEW_OPEN, VIEW_SUB, VIEW_AT, VIEW_U32LE, VIEW_U32BE, READ_RANGE, FILE_OPEN, FILE_SIZE, FILE_READ_AT, WRITE_ALL, OPCODES
} Opcode;
typedef struct { int32_t code,arg,line,col; } Ins;
typedef struct {
    unsigned fx;
    char name[NAMECAP];
    int start,stop,params,reads,count,out;
    unsigned char types[LOCALS];
    char *edits[LOCALS];
} Function;
extern char names[BYTES+LIMIT+1];
extern Function functions[OPS];
extern Ins code[CODEMAX];
extern int nc,nfn;
extern uint64_t instruction_limit;
extern unsigned vm_frame_limit;
extern bool vm_expand_frames;
extern uint64_t vm_timeout_ms,vm_native_limit,vm_io_limit;

// Single verified module, one active invocation, same thread only.
// Do not replace the module or change grants while suspended. Begin and
// resume return VM_YIELDED or a terminal process status. Invalid transitions
// leave the invocation intact. Cancel releases all suspended frames.
enum { VM_YIELDED=-1, VM_INVALID=-2, VM_QUANTUM=4096 };
int vm_begin(int argc,char **argv,bool app);
int vm_resume(unsigned quantum);
int vm_cancel(void);
int execute_managed(void);
extern size_t heap_limit;
extern bool effects,allow_console,slb4;
bool grant_write(const char *dir);
bool write_allowed(void);
bool grant_read(const char *dir);
bool read_allowed(void);
// Source-independent typed operands for the extended instruction set.
enum { VNUM=32, VTEXT, VMAKE, VWITH, VTAG, VGET, VLEN, VLIST, VAPPEND, VLENGTH, VAT, VBYTES };
typedef struct {
    int op,out,slot,n;
    unsigned char input[MEMBERS+1],field[MEMBERS+1];
    uint64_t bits;
    const char *text;
} Operand;
typedef struct {int first,count,index;} Pattern;
extern Operand operands[CODEMAX];
extern Pattern patterns[CODEMAX];
bool lower(void);
bool validate_operand(const Operand *v);
bool emit_module(void);
bool verify(void);
bool io_result(int t,int opcode);
bool save_module(const char *file);
bool save_module_hashed(const char *file,unsigned char *digest);
bool build_map(const char *file);
bool read_module(const char *file);
bool read_module_from_memory(const unsigned char *bytes,size_t length);
#ifdef SUNLESS_CLI
extern bool cli_compiling;
const unsigned char *cli_module_image(size_t *length);
void cli_reset_stats(void);
void cli_reset_files(void);
#endif
int describe(const char *symbol);
int execute_main(void);
int execute(int argc,char **argv);
#endif
