"""M6.3 compare normalized inferred types and the first semantic failure."""
from pathlib import Path
import json
import os
import random
import subprocess
import sys
import tempfile
import unittest

from m6_lexer import ROOT, TMP, LIMIT, VM, call, digest
sys.path.insert(0,str(ROOT / 'tools'))
from check_bundle import pack

SEED = 6302026
DRIVER = ROOT / 'compiler_sun/Check.sun'
PRIMITIVES = ['', 'I32','U64','F32','F64','Bool','Unit','Text','Bytes','IoError',
              'FileReader','Option','Result','List','ByteView']


def build(folder,san):
    exe=folder/'check-ref'
    flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if san else ['-O2']
    files=[f for f in sorted(Path('compiler').glob('*.c')) if f.stem!='diagnostics']
    subprocess.run([os.environ.get('CC','cc'),'-std=c17','-Icompiler','-Iruntime',
                    '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',*flags,
                    *files,'tests/check_reference.c','-lcrypto','-lm','-o',exe],check=True)
    return exe


def normalize(result,raw,root_size):
    if result['tag']=='Failed':
        e=result['values'][0]
        return 'E {code} {startByte} {endByte}\n'.format(**e).encode()
    facts,tree=result['values']
    ts=tree['tokens']
    ns=tree['nodes']
    def word(i):
        return raw[ts[i]['startByte']:ts[i]['endByte']].decode()
    names={}
    for i,n in enumerate(ns,1):
        a=n['first']
        if n['kind']==201:
            module='' if a==0 else ''.join(map(word,range(a+1,n['limit'])))+'.'
        if n['kind'] in (104,105):
            names[i+100]=module+word(a+1+(word(a)=='pub'))
    def typename(t):
        if 0<t<len(PRIMITIVES):
            return PRIMITIVES[t]
        if t>=1000000:
            return word(t-1000000)
        cell=facts[t-33]
        assert abs(cell['tagId'])==1 and cell['site']
        head=cell['site']
        name=names[head] if head>100 else PRIMITIVES[head]
        args=[]
        index=cell['ty']
        while index:
            item=facts[index-33]
            assert item['site']==0 and abs(item['tagId'])==1
            args.append(typename(item['ty']))
            index=item['extra']
        return name+('<'+','.join(args)+'>' if args else '')
    rows=[b'OK\n']
    for f in facts:
        if f['tagId'] not in (2,4):
            continue
        a=ts[f['site']]['startByte']
        tag='T' if f['tagId']==4 else 'B'
        b=ts[f['extra'] if tag=='T' else f['site']]['endByte']
        if a<root_size:
            rows.append(f"{tag} {a} {b} {typename(f['ty'])}\n".encode())
    return b''.join(sorted(rows))


def generated():
    rand=random.Random(SEED)
    for i in range(1000):
        name='Var'+str(i)
        number=rand.randrange(1,100000)
        expr=f'(add {name} {number})'
        for j in range(rand.randrange(4)):
            expr=rand.choice([f'(if true {expr} {name})',f'(mul {number} {expr})',f'(neg {expr})'])
        body=f'op F in [{name}:I32] read [] edit [] fx [] out I32 give {expr} end'
        mode=rand.randrange(10)
        if mode==0: body=body.replace('out I32','out Bool')
        if mode==1: body=body.replace('add ','Missing ')
        if mode==2: body=body.replace(f'add {name}', 'add')
        if mode==3: body=body.replace(':I32]',f':I32 {name}:Bool]')
        if mode==4: body=body.replace(f'add {name}', 'add true')
        if mode==5: body=f'op F in [{name}:Text] read [] edit [] fx [] out Text let z:Text := (take {name}) give (take {name}) end'
        if mode==6: body=f'op F in [{name}:Option<I32>] read [] edit [] fx [] out I32 give (match {name} [Some [x] x]) end'
        yield 'module Case\n'+body, mode<7


class Semantic(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        TMP.mkdir(exist_ok=True)
        tmp=tempfile.TemporaryDirectory(dir=TMP)
        cls.addClassCleanup(tmp.cleanup)
        cls.work=Path(tmp.name)
        cls.san=VM.name.endswith('-san')
        cls.ref=build(cls.work,cls.san)
        cls.mod=cls.work/'checker.slb'
        call(VM,'build',DRIVER,cls.mod)
        if call(VM,'verify',cls.mod).stdout.strip()!=b'OK SLB4':
            raise AssertionError('SLB4 required')
        cls.folder=cls.work/'vm'
        cls.folder.mkdir()
        cls.rows=[]
        cls.report=TMP/('m6-check-san.json' if cls.san else 'm6-check.json')
        cls.report.unlink(missing_ok=True)

    @classmethod
    def tearDownClass(cls):
        files=['tests/m6_check.py','tests/semantic_cases.json','tests/check_reference.c','tools/check_bundle.py']
        files+=sorted(map(str,Path('compiler').glob('*.[ch]')))
        data=dict(seed=SEED,version=call(VM,'--version').stdout.decode().split()[1],
                  binary=digest(cls.mod.read_bytes()),files={f:digest(Path(f).read_bytes()) for f in files},
                  cases=cls.rows)
        cls.report.write_text(json.dumps(data,indent=2)+'\n')

    def check(self,raw):
        (self.folder/'input').write_bytes(raw)
        out=call(VM,'--steps',LIMIT,'--allow-read',self.folder,'exec',self.mod,'Check','input').stdout
        result=json.loads(out)
        self.assertEqual(result['tag'],'Ok')
        return result['values'][0]

    def compare(self,name,path,root=None,negative=False):
        raw=pack(path,root)
        ref=b''.join(sorted(call(self.ref,path,root or '').stdout.splitlines(True)))
        self.assertEqual(ref.startswith(b'E '),negative,(name,ref[:100]))
        result=self.check(raw)
        actual=normalize(result,raw,len(path.read_bytes()))
        if ref!=actual:
            fail=TMP/'check-mismatch'
            fail.mkdir(exist_ok=True)
            for filename,blob in [('input.sun',raw),('reference.txt',ref),('sunless.txt',actual)]:
                (fail/filename).write_bytes(blob)
            i=next((i for i,(a,b) in enumerate(zip(ref,actual)) if a!=b),min(len(ref),len(actual)))
            self.fail((name,i,ref[i:i+100],actual[i:i+100]))
        code=ref.split()[1].decode() if negative else None
        if code in ('SL-I006','SL-I009'):
            self.assertEqual(result['values'][0]['category'],'SL-N003')
        self.rows.append(dict(name=name,input=digest(raw),reference=digest(ref),sunless=digest(actual),
                              error=code,types=ref.count(b'T '),bindings=ref.count(b'B ')))

    def test_corpus(self):
        for folder in ('examples','compiler_sun','tests'):
            for path in sorted(Path(folder).rglob('*.sun')):
                root=Path('examples/project') if path.parent==Path('examples/project/Engine') else None
                self.compare(str(path),path,root,folder=='tests')

    def test_legacy_negatives(self):
        cases=json.loads(Path('tests/semantic_cases.json').read_text())
        for i,c in enumerate(cases):
            directory=self.work/str(i)
            directory.mkdir()
            module=c['source'].split('module',1)[1].split()[0]
            for key,source in {module:c['source'],**c['deps']}.items():
                f=directory/(key.replace('.','/')+'.sun')
                f.parent.mkdir(exist_ok=True,parents=True)
                f.write_text(source)
            self.compare(f"negative/{c['origin']}/{i}",directory/(module.replace('.','/')+'.sun'),directory,True)

    def test_generated(self):
        source=self.work/'Case.sun'
        seen=set()
        for i,(raw,bad) in enumerate(generated()):
            seen.add(raw)
            source.write_text(raw)
            self.compare(f'generated/{i}',source,None,bad)
        self.assertEqual(len(seen),1000)

    def test_effect_paths(self):
        path=self.work/'Case.sun'
        def proc(name,mask,body):
            return f'proc {name} in [] read [] edit [] fx [{mask}] out Unit do {body} give unit end\n'
        for i,fx in enumerate(['console.write','fs.read','fs.write']):
            tail=proc('Leaf',fx,'')+proc('Mid',fx,'run v:Unit := (Leaf [] [] [])')
            for allowed in [False,True]:
                source=proc('Root',fx if allowed else '', 'run u:Unit := (Mid [] [] [])')+tail
                path.write_text('module Case\n'+source)
                self.compare(f'chain/{i}/{allowed}',path,None,not allowed)
        circle=proc('A','fs.write','run v:Unit := (B [] [] [])')+proc('B','','run u:Unit := (A [] [] [])')
        path.write_text('module Case\n'+circle)
        self.compare('chain/cycle',path,None,True)

    def test_flow(self):
        path=self.work/'Case.sun'
        for i,(body,bad) in enumerate([
            ('when b do let x:Text := (take s) end',True),
            ('when b do let x:Text := (take s) return (take x) end',False),
            ('when b do let x:Text := (take s) set s := "new" end',False),
            ('while b do let x:Text := (take s) end',True),
            ('while b do let x:Text := (take s) set s := (take x) end',False),
            ('let t:Text := (if b (take s) (take s))',True),
            ('let t:Text := (if b (take s) (take s)) set s := (take t)',False),
        ]):
            path.write_text('module Case proc P in [b:Bool] read [] edit [] fx [] out Text '
                            'do var s:Text := "ő" '+body+' give (take s) end')
            self.compare(f'flow/{i}',path,None,bad)

    def test_numeric_limits(self):
        path=self.work/'Case.sun'
        for t,limit in [('I32',2**31),('U64',2**64),('F32',2**128-2**103),('F64',2**1024-2**970)]:
            for delta in [-1,0,1]:
                literal=str(limit+delta)+('.0' if t.startswith('F') else '')
                path.write_text(f'module Case op F in [] read [] edit [] fx [] out {t} give {literal} end')
                self.compare(f'numeric/{t}/{delta}',path,None,delta>=0)

    def test_constant(self):
        result=self.check(b'module Case pub const Limit:I32 := (add 1 2) end')
        self.assertEqual(result['tag'],'Checked')
        result=self.check(b'module Case pub const Limit:I32 := false end')
        self.assertEqual(result['values'][0]['code'],'SL-T001')

    def test_grant(self):
        call(VM,'exec',self.mod,'Check','input',expected=5)


if __name__=='__main__':
    unittest.main(failfast=True)
