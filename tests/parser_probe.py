"""Insert read-only probes in temporary copies. Reject stale hook sites."""
import os
from pathlib import Path
import subprocess

PRELUDE = """
extern int used, keyword(int);
extern void bind_site(int,int);
extern void observe(int,int,int,int);
"""
SCOPES = """
typedef struct {int kind,first,base;} Scope;
static void leave(Scope *s){ observe(s->kind,s->first,pos,s->base); }
#define TRACE(k,a) Scope scope __attribute__((cleanup(leave)))={k,a,used}
"""

def patch(source, old, new):
    if source.count(old)!=1:
        raise RuntimeError(f"review parser probe at {old!r}")
    return source.replace(old,new)

def build(folder, sanitized):
    src=Path("compiler")
    parser=(src/"parser.c").read_text()
    modules=(src/"modules.c").read_text()
    parser=patch(parser,"static jmp_buf recovery;",SCOPES+"static jmp_buf recovery;")
    # Capture nodes where the reference actually constructs them. Scope exit
    # covers early returns. longjmp discards the entire partial tree.
    for site,kind,start in [
        ("static Type parse_type(int depth){","203","pos"),
        ("static void members(Arm *a,Data *d){","208","pos"),
        ("int n=name(),i=a->count;","204","pos-1"),
        ("int a=name();","212","pos-1"),
        ("static void type_parameters(Op *o){","209","pos-1"),
        ("static void declaration(void){",'keyword(pos+is(pos,"pub"))',"pos"),
        ("int k=s->key=pos++;","keyword(k)","k"),
        ("need(\"(\",0); s->callee=name();","207","pos-2"),
        ("Branch *b=branches+nb; tail=&b->next;","205","pos-1"),
        ("int n=name();need(\":=\",0);","206","pos-2"),
        ("s->key=name(); need(\":=\",0); s->val=expr(1);","206","s->key"),
        ("static void parameters(Op *o,const char *label){","208","pos+1"),
    ]:
        if site.startswith("s->key=name"):
            # Start before the expression so its subtree belongs to the assignment.
            parser=patch(parser,site,'TRACE(206,pos); '+site)
        else:
            parser=patch(parser,site,site+f' TRACE({kind},{start});')
    parser=patch(parser,'static void empty_list(const char *label){',
                 'static void empty_list(const char *label){ TRACE(strcmp(label,"fx")?208:0,pos+1);')
    parser=patch(parser,'e->first=pos;', '''e->first=pos;
    int head=is(pos,"(")?keyword(pos+1):0;
    TRACE(!head?210:head==1?211:head,pos);''')
    parser=patch(parser,'Field *f=&fields[nf++];','Field *f=&fields[nf++]; int base=used;')
    parser=patch(parser,'view_parameter=0;', 'view_parameter=0; observe(204,f->name,pos,base);')
    parser=patch(parser,'if(local){need(":=",0); f->expr=expr(1);}',
                 'if(local){need(":=",0); f->expr=expr(1); observe(121,f->name-1,pos,base);}')
    parser=patch(parser,'while(accept(".")) name();','while(accept(".")) name(); observe(201,1,pos,used);')
    modules=patch(modules,'strcpy(m->name,declared);','observe(201,m->first,p,used); strcpy(m->name,declared);')
    modules=patch(modules,'int alias=p++;','int alias=p++; observe(202,start-1,p,used);')
    parser=patch(parser,'Op *o=resolve(target);','Op *o=resolve(target); if(o) bind_site(target,o->name);')
    parser=patch(parser,'if(t||def){','if(imported_type&&(t||def)) bind_site(ref,def?def->name:type_token[t]); if(t||def){')
    modules=patch(modules,'if(!modules[target].status&&!visit(target)) return false;',
                  'if(!modules[target].status&&!visit(target)) return false; bind_site(start,modules[target].first+1);')
    for name,body in [('parser',parser),('modules',modules)]:
        (folder/f'{name}.c').write_text(PRELUDE+body)
    files=[f for f in sorted(src.glob('*.c')) if f.stem not in {'diagnostics','parser','modules'}]
    flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitized else ['-O2']
    exe=folder/'parser-ref'
    subprocess.run([os.environ.get('CC','cc'),'-std=c17','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Icompiler','-Iruntime',*flags,
                    *files,folder/'parser.c',folder/'modules.c','tests/parser_reference.c',
                    '-Wl,--wrap=analyze','-lcrypto','-lm','-o',exe],check=True)
    return exe
