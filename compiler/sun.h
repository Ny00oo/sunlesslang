#ifndef SUN_H
#define SUN_H
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { NAMECAP=256, TYPE_ARGS=8, COPY=1, NUMBER=2, INTEGER=4, EQUATABLE=8 };
enum { BYTES=1048576, FILE_TOKENS=32768, LIMIT=49152, OPS=1024, LOCALS=512, DEPTH=96, ERRORS=128 };
typedef enum { End, Word, Num, Sym, Decimal, String } Kind;
typedef enum { Bad, Int, Bool, Unit, Real, Double, Text, U64, FirstUser } Type;
typedef struct { int a,b,line,col; Kind kind; } Token;
typedef struct { int first,last,head,child,next,slot,label,arm,aux; Type type,hint; int arity,target,type_at[TYPE_ARGS]; Type types[TYPE_ARGS]; } Expr;
typedef struct { int name,decl,expr; bool active,mut,pattern; Type type; } Field;
typedef struct { int kind,body,reads,params,name,first,inputs,count,result,outdecl; Type out; bool pub,host; unsigned fx,used_fx; int arity,start,body_token,first_node,last_node; Type types[TYPE_ARGS]; bool instance; } Op;
enum { Pure, Proc, System };
typedef struct {int key,slot,val,other,body,alt,next,limit,callee,split1,split2;} Stmt;
extern Stmt stmts[LIMIT+2];
extern bool m2,m3;
int lookup(Op *o,int token);
void check_m2(Op *o);
Type infer(Op *o,int visible,int id);
void expect(int id,Type want,int ref);
extern char src[BYTES+1], snapshot[65];
extern int size, nt, no, errors;
extern Token tok[LIMIT+2];
extern Expr tree[LIMIT+2];
extern Field fields[LIMIT+2];
extern Op ops[OPS],templates[OPS];
extern int template_count,symbol_end;
bool operation_name(char *buf,int token,int arity,const Type *args);
Type parameter_type(int token,unsigned rules);
unsigned capabilities(Type t);
Op *instantiate(Op *def,Type *args);
Op *bind_call(Op *caller,Op *def,Expr *call);
Type substitute(Type t,Op *def,Expr *call);
bool load(const char *file);
bool lex(void);
bool is(int i,const char *s);
bool same(int i,int j);
bool in_words(int i,const char *list);
bool builtin(int i);
bool protected_name(int i);
void parse(void);
void analyze(void);
Op *resolve(int name);
void check_op(Op *op);
const char *type_name(Type type);
void issue(const char *code,int first,int last,const char *msg,
           const char *want,const char *got,int related);
void error_at(const char *code,int pos,const char *msg);
void report(const char *path,bool json,bool ast);
void dump_ast(void);
void quote(const char *s,int len);
void token_json(int i);
#include "data.h"
#include "modules.h"
const char *standard_source(const char *name);
Type io_error_type(void);
Type bytes_type(void);
Type view_type(void);
Type reader_type(void);
enum { FX_CONSOLE=1, FX_READ=2, FX_WRITE=4 };
const char *effect_list(unsigned fx);
#endif
