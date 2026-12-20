"""M6.0 SLB4, dynamic lists and capability-scoped output."""
import errno
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
import jsonschema
from slb2 import Layout,run

DEMO=Path("examples/bootstrap").resolve()
OUTPUT=DEMO/"Output.sun"
TOKENS=DEMO/"Tokens.sun"
FAULT=Path(".tmp/read-faults").resolve()
MAX=2**64-1
SOURCE="""module Lists
pub op Empty in [] read [] edit [] fx [] out List<I32> give (list<I32>) end
pub op Owned in [] read [] edit [] fx [] out List<Text>
 give (append (append (list<Text>) "a") "b")
end
pub op Nested in [] read [] edit [] fx [] out List<List<I32>>
 give (append (list<List<I32>>) (append (list<I32>) 3))
end
pub op Same in [] read [] edit [] fx [] out Bool
 give (eq (append (list<I32>) 1) (list<I32>))
end
pub op Pack in [a:U64] read [] edit [] fx [] out Option<Bytes>
 give (toBytes (append (append (list<U64>) 0) a))
end
pub op Pick in [idx:U64] read [] edit [] fx [] out Option<I32>
 give (at (append (list<I32>) 17) idx)
end
pub op Size in [] read [] edit [] fx [] out U64 give (length (list<I32>)) end
"""
def ok(x): return {"tag":"Ok","values":[x]}
def some(x): return {"tag":"Some","values":[x]}
NONE={"tag":"None","values":[]}

class Bootstrap(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.out=self.root/"out"
        self.out.mkdir()
        self.grant=("--allow-write",self.out)
        self.src=self.root/"Lists.sun"
        self.src.write_text(SOURCE)
        self.bin=self.root/"demo.slb"

    def result(self,*args):
        p=run(*args)
        self.assertIn(b"live_bytes=0",p.stderr)
        return json.loads(p.stdout)

    def test_denial(self):
        run("build",OUTPUT,self.bin)
        for action,file in [("run",OUTPUT),("exec",self.bin)]:
            for flags in [(),("--allow-read",self.out),("--allow","console.write")]:
                p=run(*flags,action,file,"SavePair","missing",0,255,cwd=self.root,status=5)
                self.assertIn(b"SL-F002 host denied fs.write",p.stderr)
        self.assertFalse((self.root/"missing").exists())
        self.assertFalse(list(self.out.iterdir()))

    def test_grants(self):
        link=self.root/"alias"
        link.symlink_to(self.out)
        for flags in [("--allow-write",link),self.grant+self.grant,("--allow","fs.write")]:
            run(*flags,"run",OUTPUT,"SavePair","bad",1,2,status=2)
        run(*self.grant,"run",OUTPUT,"CopyFile","a","b",status=5)
        self.assertFalse(list(self.out.iterdir()))

    def test_type_and_effect(self):
        p=self.root/"Output.sun"
        for fx in ["","fs.read","fs.write fs.write"]:
            p.write_text(OUTPUT.read_text().replace("fx [fs.write]",f"fx [{fx}]"))
            self.assertIn(b"SL-F001",run("check4","--json",p,status=1).stdout)
        d=json.loads(run("describe",OUTPUT,"std.fs.WriteAll").stdout)
        self.assertEqual(d["fx"],["fs.write"])
        self.assertEqual(d["out"],"Result<Unit,IoError>")
        self.assertEqual([(a["name"],a["mode"],a["type"]) for a in d["params"]],
                         [("path","in","Text"),("data","in","Bytes")])
        self.assertEqual(json.loads(run("describe",OUTPUT,"CopyFile").stdout)["fx"],["fs.read","fs.write"])

    def test_paths(self):
        outside=self.root/"outside"
        outside.mkdir()
        victim=outside/"target"
        victim.write_bytes(b"untouched")
        (self.out/"link").symlink_to(outside)
        (self.out/"target").symlink_to(victim)
        os.link(victim,self.out/"hard")
        os.mkfifo(self.out/"fifo")
        for path in ["",".","..","../escape","a/../../escape",str(outside/"attack"),"link/attack",
                     "target","hard","fifo","a//b","a/./b","a/","a\\b","a:b","a\nb","x"*4096]:
            result=self.result(*self.grant,"run",OUTPUT,"SavePair",path,1,2)
            self.assertEqual(result["tag"],"Err",path)
        self.assertEqual(victim.read_bytes(),b"untouched")
        self.assertEqual(list(outside.iterdir()),[victim])
        self.assertFalse((self.root/"escape").exists())
        self.assertEqual(sorted(p.name for p in self.out.iterdir()),["fifo","hard","link","target"])

    def test_write(self):
        (self.out/"nested").mkdir()
        path="nested/árvíz.slb"
        run("build",OUTPUT,self.bin)
        self.assertEqual(self.result(*self.grant,"exec",self.bin,"SavePair",path,0,255),ok(None))
        self.assertEqual(self.result(*self.grant,"run",OUTPUT,"SavePair",path,1,2),
                         dict(tag="Err",values=[dict(code=errno.EEXIST)]))
        self.assertEqual((self.out/path).read_bytes(),b"\x00\xff")
        self.assertEqual(self.result(*self.grant,"run",OUTPUT,"SavePair","bad",256,1)["tag"],"Err")
        self.assertFalse((self.out/"bad").exists())

    def test_faults(self):
        for mode,code in [("full",errno.ENOSPC),("zero",errno.EIO),("retry",0)]:
            p=subprocess.run([FAULT,*self.grant,"run",OUTPUT,"SavePair",mode,"0","255"],
                env=dict(os.environ,WRITE_FAULT=mode,SUNLESS_AUDIT="1"),capture_output=True,timeout=10)
            self.assertEqual(p.returncode,0,p.stderr)
            self.assertIn(b"live_bytes=0",p.stderr)
            self.assertNotIn(b"Sanitizer",p.stderr)
            self.assertNotIn(b"runtime error:",p.stderr)
            self.assertEqual(json.loads(p.stdout),dict(tag="Err",values=[dict(code=code)]) if code else ok(None))
            self.assertEqual((self.out/mode).exists(),not code)
        self.assertEqual((self.out/"retry").read_bytes(),b"\0\xff")

    def test_copy_module(self):
        run("build",TOKENS,self.bin)
        for name,data in [("token",self.bin.read_bytes()),("empty",b""),("raw",bytes(range(256))*1024)]:
            (self.root/name).write_bytes(data)
            self.assertEqual(self.result("--allow-read",self.root,*self.grant,"run",OUTPUT,"CopyFile",name,name),ok(None))
            self.assertEqual((self.out/name).read_bytes(),data)
        self.assertEqual(run("verify",self.out/"token").stdout,b"OK SLB4\n")
        self.assertEqual(self.result("exec",self.out/"token","ScanProbe",5,4),some(dict(kind=4,offset=4)))

    def test_bounds_and_growth(self):
        run("build",TOKENS,self.bin)
        for n,i in [(0,0),(1,0),(1,1),(4,3),(5,4),(257,256),(10000,9999),(10000,10000),(10000,MAX)]:
            want=some(dict(kind=i,offset=i)) if i<n else NONE
            for action,file in [("exec",self.bin),("run",TOKENS)]:
                self.assertEqual(self.result(action,file,"ScanProbe",n,i),want)

    def test_lists(self):
        run("build",self.src,self.bin)
        self.src.unlink()
        for name,want in [("Empty",[]),("Owned",["a","b"]),("Nested",[[3]]),("Same",False),("Size",0)]:
            self.assertEqual(self.result("exec",self.bin,name),want)
        for i in [0,1,255,256,MAX]:
            self.assertEqual(self.result("exec",self.bin,"Pick",i),some(17) if i==0 else NONE)
            self.assertEqual(self.result("exec",self.bin,"Pack",i),some({"hex":f"00{i:02x}"}) if i<256 else NONE)

    def test_diagnostics(self):
        for body,code in [
            ("(length 1)","SL-T001"),("(at (list<I32>) -1)","SL-T001"),
            ("(length (append (list<I32>) true))","SL-T001"),
            ("(at (list<Text>) 0)","SL-T001"),("(length (list<ByteView>))","SL-M004"),
            ("(length (append xs 1))","SL-M003"),("(length (append (take xs) (length xs)))","SL-M001")]:
            self.src.write_text("module Lists\npub op F in [] read [] edit [] fx [] out U64 let xs:List<U64> := (list<U64>) give "+body+" end")
            self.assertIn(code.encode(),run("check4","--json",self.src,status=1).stdout,body)

    def test_layout(self):
        d=json.loads(run("describe",self.src,"Owned").stdout)
        self.assertEqual(d["layouts"]["List<Text>"],dict(kind="list",copy=False,typeArguments=["Text"],arms=[]))
        d["contract"]=json.loads(Path("spec/api/rules.json").read_text())["op"]
        jsonschema.validate(d,json.loads(Path("spec/api/index.schema.json").read_text()))

    def reject(self,raw,offset,value):
        payload=bytearray(raw[:-32])
        struct.pack_into("<I",payload,offset,value)
        self.bin.write_bytes(payload+hashlib.sha256(payload).digest())
        self.assertIn(b"SL-B001",run("verify",self.bin,status=3).stderr)

    def test_verifier(self):
        run("build",OUTPUT,self.bin)
        raw=self.bin.read_bytes()
        layout=Layout(raw)
        self.reject(raw,layout.effects[2],2)
        self.reject(raw,layout.effects[-1],0)
        self.reject(raw,layout.effects[-1],8)
        self.reject(raw,layout.find(50)+4,1)
        self.reject(raw,layout.find(24,40)+40,2)
        self.reject(raw,raw.index(b"List<U64>")+9,0)
        self.reject(raw,layout.find(24,39)+20,1)

if __name__=="__main__":
    unittest.main()
