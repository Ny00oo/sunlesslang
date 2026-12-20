// One complete, bounded dependency graph per compiler invocation.
enum { MODULES=128, MODNAME=192, IMPORTS=1024 };
typedef struct {
    char name[MODNAME],path[MODNAME+5];
    int first,body,last,offset,length,status;
} Module;
extern Module modules[MODULES];
extern int file_id[LIMIT+2],qualifier[LIMIT+2],module_count;
extern int type_token[MAXTYPE];
extern bool type_public[MAXTYPE],project;
extern const char *source_root;
bool lex_from(int start);
void parse_from(int first);
bool load_project(const char *entry,bool strict);
int imported(int alias);
int symbol_module(int token);
bool public_type(Type t);
bool symbol_name(char *buf,int cap,int token);
extern bool manifest_mode;
void graph_json(void);
