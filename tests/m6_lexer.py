"""M6.1 compare raw stdout, including token bytes, first diagnostic and EOF."""
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
VM=Path(os.environ.get("SUNLESS","./sunless")).resolve()
REF=Path(os.environ.get("LEXREF",".tmp/lexer-ref")).resolve()
DRIVER=ROOT/"compiler_sun/Driver.sun"
LIMIT=500000000
SEED=6102026
TMP=ROOT/".tmp"

def digest(data):
    return sha256(data).hexdigest()

def call(*args,expected=0):
    p=subprocess.run(list(map(str,args)),capture_output=True,timeout=90,
                     env=dict(os.environ,SUNLESS_AUDIT="1"))
    if p.returncode!=expected or b"Sanitizer" in p.stderr or b"runtime error:" in p.stderr:
        raise AssertionError((args,p.returncode,p.stderr[:800]))
    if expected==0 and "exec" in args and b"live_bytes=0" not in p.stderr:
        raise AssertionError(p.stderr[:400])
    return p

def generated():
    rng=random.Random(SEED)
    parts=[b"_",b"systemClock",b"x9",b"\t",b" ",b"\r\n",b"\n",b"#comment\n",b":=",b">>",
           b"0",b"-123",b"1.0",b"0.023",b'"a#b"',b'"\\n\\t"', '"é🙂"'.encode(),b"List<I32>",
           b"module",b"pub",b"op",b"end",b"(add x 1)",b"[x:U64]",b"true"]
    bad=[b"\x00",b"\x80",b"\xc0\x80",b"\xed\xa0\x80",b"\xf4\x90\x80\x80",b"\r!",b"00",
         b"-01",b"1e5",b"1.",b"1.2x",b'"\\q"',b'"unterminated',b"$",b"\\",b"\xef\xbb\xbf"]
    seen=set()
    for i in range(1000):
        s=b" ".join(rng.choice(parts) for _ in range(rng.randrange(1,14)))
        if i%4==0:
            s+=b" "+rng.choice(bad)
        elif i%4==1:
            j=rng.randrange(len(s)+1)
            s=s[:j]+bytes([rng.randrange(256)])+s[j:]
        elif i%4==2:
            s=s[:rng.randrange(len(s)+1)]
        else:
            s=b"\xef\xbb\xbf"+s
        if s in seen:
            s=b"#case "+str(i).encode()+b"\n"+s
        seen.add(s)
        yield s

class Lexer(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        TMP.mkdir(exist_ok=True)
        if "LEXREF" not in os.environ:
            call("make",".tmp/lexer-ref")
        tmp=tempfile.TemporaryDirectory(dir=TMP)
        cls.addClassCleanup(tmp.cleanup)
        cls.folder=Path(tmp.name)
        cls.mod=cls.folder/"lexer.slb"
        cls.sun=cls.folder/"sun"
        cls.c=cls.folder/"c"
        cls.sun.mkdir()
        cls.c.mkdir()
        call(VM,"build",DRIVER,cls.mod)
        call(VM,"verify",cls.mod)
        cls.args=[VM,"--steps",LIMIT,"--allow-read",cls.sun,"exec",cls.mod,"Lex","input"]
        cls.rows=[]

    @classmethod
    def tearDownClass(cls):
        report=dict(seed=SEED,version=call(VM,"--version").stdout.decode().split()[1],
                    reference_sha256=digest((ROOT/"compiler/lexer.c").read_bytes()),
                    source_sha256=digest((ROOT/"compiler/source.c").read_bytes()),
                    adapter_sha256=digest((ROOT/"tests/lexer_reference.c").read_bytes()),
                    module_sha256=digest(cls.mod.read_bytes()),cases=cls.rows)
        suffix="-san" if REF.name.endswith("-san") else ""
        (TMP/f"m6-lexer{suffix}.json").write_text(json.dumps(report,indent=2)+"\n")

    def compare(self,name,raw):
        (self.c/"input").write_bytes(raw)
        (self.sun/"input").write_bytes(raw)
        a=call(REF,self.c/"input").stdout
        b=call(*self.args,"false").stdout
        if a!=b:
            failure=TMP/"lexer-mismatch"
            failure.mkdir(exist_ok=True)
            for path,data in [("input",raw),("reference.json",a),("sunless.json",b)]:
                (failure/path).write_bytes(data)
            i=next((k for k,(x,y) in enumerate(zip(a,b)) if x!=y),min(len(a),len(b)))
            self.fail((name,SEED,digest(raw),i,a[i:i+110],b[i:i+110]))
        report=json.loads(b)["values"][0]
        diag=report["diagnostic"]["values"]
        self.rows.append(dict(name=name,input=digest(raw),reference=digest(a),sunless=digest(b),
                              tokens=len(report["tokens"]),error=diag[0]["code"] if diag else None))
        pos=0
        for token in report["tokens"]:
            lo,hi=token["startByte"],token["endByte"]
            self.assertTrue(pos<=lo<=hi<=len(raw),name)
            self.assertEqual(bytes.fromhex(token["text"]["hex"]),raw[lo:hi],name)
            pos=hi
        if not diag:
            self.assertEqual((report["tokens"][-1]["kind"],pos),(0,len(raw)))
        return report

    def strict(self,raw):
        (self.sun/"input").write_bytes(raw)
        return json.loads(call(*self.args,"true").stdout)["values"][0]

    def test_examples(self):
        for folder in ("examples","compiler_sun","tests"):
            paths=sorted((ROOT/folder).rglob("*.sun"))
            self.assertTrue(paths)
            for path in paths:
                self.compare(str(path.relative_to(ROOT)),path.read_bytes())

    def test_lexemes(self):
        for i,s in enumerate([b"",b"\xef\xbb\xbf",b"  \t\r\n#x",b"module X\r\n#ok\n_ systemClock",
            b"()[]:.<>,:=>><<",b"0 -0 1 -12 0.125 -4.5 "+b"9"*1024,
            b'"#\\\\\\"\\n\\r\\t"',b"#\x01\nx",'"É🧪ő" y # á\n"é"'.encode(),
            b'"\xc2\x80\xdf\xbf\xe0\xa0\x80\xed\x9f\xbf\xf0\x90\x80\x80\xf4\x8f\xbf\xbf"']):
            self.assertEqual(self.compare(f"valid/{i}",s)["diagnostic"]["tag"],"None")

    def test_invalid(self):
        cases=[b"\r",b"#\r",b"=",b"@",b"-",b"+1",b"007",b"-00",b"0x1",b"12_3",b"2e3",
               b"1.",b"1.a",b"1.0x",b'"\n"',b'"\t"',b'"abc',b'"\\',b'"\\a"',b'"\\u{41}"',
               b"\xef\xbb\xbf\xef\xbb\xbf", "át".encode(),b'a\r\n  "\xc3\xa9\\z"']
        for i,s in enumerate(cases):
            d=self.compare(f"error/{i}",s)["diagnostic"]["values"][0]
            self.assertEqual(d["code"],"SL-L001")

    def test_utf8(self):
        bad=[b"\0",b"\x80",b"\xbf",b"\xc0\x80",b"\xc1\xbf",b"\xc2",b"\xc3x",b"\xe0\x9f\xbf",
             b"\xed\xa0\x80",b"\xe1\x80",b"\xe1\x80x",b"\xf0\x8f\xbf\xbf",b"\xf4\x90\x80\x80",
             b"\xf5\x80\x80\x80",b"\xf0\x90\x80",b"\xf1\x80\x80x",b"\xfe",b"\xff"]
        for i,x in enumerate(bad):
            for j,prefix in enumerate([b"x ",b"# ",b'"abc']):
                d=self.compare(f"utf8/{i}/{j}",prefix+x)["diagnostic"]["values"][0]
                self.assertEqual((d["code"],d["startByte"],d["endByte"]),("SL-L001",len(prefix),len(prefix)+1))

    def test_generated(self):
        for i,s in enumerate(generated()):
            self.compare(f"generated/{i}",s)

    def test_limits(self):
        for n in (32768,32769):
            d=self.compare(f"tokens/{n}",b"("*n)["diagnostic"]["values"]
            self.assertEqual([x["code"] for x in d],[] if n==32768 else ["SL-V001"])
        self.compare("one-miB",b"#"+b"x"*(1048576-2)+b"\n")

    def test_spec(self):
        for text in [r'"\u{0}"',r'"\u{1F642}"',r'"\u{10ffff}"',r'"\u{000041}"']:
            d=self.strict(text.encode())
            self.assertEqual(d["diagnostic"]["tag"],"None")
            self.assertEqual(d["tokens"][0]["text"]["hex"],text.encode().hex())
        for text in [r'"\u{}"',r'"\u{D800}"',r'"\u{110000}"',r'"\u{1234567}"',r'"\u{12"',r'"\u{x}"','"\x7f"','"\x85"']:
            self.assertEqual(self.strict(text.encode())["diagnostic"]["values"][0]["code"],"SL-L001")
        r=self.strict('\ufeff"é🙂" X\r\n_'.encode())
        self.assertEqual([(t["line"],t["column"]) for t in r["tokens"]],[(1,1),(1,6),(2,1),(2,2)])
        self.assertEqual((r["tokens"][0]["startByte"],r["tokens"][0]["endByte"]),(3,11))

    def test_budget_and_grant(self):
        for arg in ("0","500000001","999999999999",str(2**64-1)):
            call(VM,"--steps",arg,"verify",self.mod)
        for arg in ("-1","+1"," 1","12x",str(2**64),""):
            call(VM,"--steps",arg,"verify",self.mod,expected=2)
        (self.sun/"input").write_bytes(b"hello")
        call(VM,"exec",self.mod,"Lex","input","false",expected=5)
        p=call(VM,"--steps",1,*self.args[3:],"false",expected=4)
        self.assertIn(b"SL-R003",p.stderr)

if __name__=="__main__":
    unittest.main(failfast=True)
