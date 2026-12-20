"""M4.5 differential checks against Python bytes and a separate SLAS encoder."""
import errno
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile
import unittest

import jsonschema
from slb2 import Layout

EXE = Path(os.getenv("SUNLESS","./sunless")).resolve()
DEMO = Path("examples/resource").resolve()
READ = ["--allow-read","data"]
LOG = ["--allow","console.write"]
MAX = 2**64-1
OPS = ["At","Slice"]+[f"ReadU{w}{e}" for w in (16,32,64) for e in ("LE","BE")]


def probe(name):
    extra = " count:U64" if name=="Slice" else ""
    length = " count" if extra else ""
    result = "Result<Option<Bytes>,IoError>" if extra else "Result<Option<U64>,IoError>"
    return f"""
pub proc {name}
  in [offset:U64{extra}] read [] edit [] fx [fs.read] out {result}
  do
    try buf:Bytes := (Fs.ReadAll ["input" 1048576] [] [])
  give (tag {result} Ok (B.{name} offset{length} buf))
end
"""


def slas(body=b"\x00\xff", version=1, kind=1, flags=0, size=None, ident=0x01020304):
    return (b"SLAS"+bytes([version,kind])+flags.to_bytes(2,"little")+
            (len(body) if size is None else size).to_bytes(4,"little")+
            ident.to_bytes(4,"big")+body)


class BytesOps(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        (self.root/"data").mkdir()
        self.file=self.root/"data/input"
        self.src=self.root/"Probe.sun"
        self.src.write_text("module Probe\nuse std.bytes as B\nuse std.fs as Fs\n"+
                            "".join(map(probe,OPS)))
        self.command("build","Probe.sun","probe.slb")
        self.resource=DEMO/"src/Resource.sun"
        self.command("build",self.resource,"resource.slb")

    def command(self,*args,rc=0,cwd=None):
        p=subprocess.run([EXE,*map(str,args)],cwd=cwd or self.root,capture_output=True,
                         timeout=8,env=dict(os.environ,SUNLESS_AUDIT="1"))
        self.assertEqual(p.returncode,rc,(args,p.stdout[:400],p.stderr[:500]))
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        if b"allocations=" in p.stderr:
            self.assertIn(b"live_bytes=0",p.stderr)
        return p.stdout

    def both(self,source,binary,*args):
        direct=self.command(*READ,"run",source,*args)
        saved=self.command(*READ,"exec",binary,*args)
        self.assertEqual(direct,saved)
        return json.loads(saved)

    def check_op(self,name,expected,*args):
        value=self.both(self.src,"probe.slb",name,*args)
        option={"tag":"None","values":[]} if expected is None else {"tag":"Some","values":[expected]}
        self.assertEqual(value,{"tag":"Ok","values":[option]},(name,args))

    def decode(self,blob,tag,fields=None):
        self.file.write_bytes(blob)
        value=self.both(self.resource,"resource.slb","Inspect","input")
        self.assertEqual(value,{"tag":"Ok","values":[{"tag":tag,"values":fields or []}]})

    def test_at(self):
        self.file.write_bytes(b"\0\xff\x80")
        for i,v in enumerate([0,255,128,None]):
            self.check_op("At",v,i)
        self.check_op("At",None,MAX)

    def test_empty(self):
        self.file.write_bytes(b"")
        self.check_op("Slice",{"hex":""},0,0)
        self.check_op("Slice",None,1,0)
        for name in OPS:
            if name!="Slice":
                self.check_op(name,None,0)

    def test_byte_orders(self):
        data=random.Random(45).randbytes(19)
        self.file.write_bytes(data)
        for name in OPS[2:]:
            width=int(name[5:7])//8
            order="little" if name.endswith("LE") else "big"
            for pos in [0,1,5,len(data)-width]:
                self.check_op(name,int.from_bytes(data[pos:pos+width],order),pos)
            self.check_op(name,None,len(data)-width+1)
            self.check_op(name,None,MAX)

    def test_unsigned(self):
        self.file.write_bytes(b"\xff"*8)
        for name in OPS[2:]:
            self.check_op(name,(1<<int(name[5:7]))-1,0)

    def test_slice(self):
        data=b"\xff\x01\x00\x02"
        self.file.write_bytes(data)
        for off,n in [(0,0),(0,4),(1,3),(2,1),(4,0)]:
            self.check_op("Slice",{"hex":data[off:off+n].hex()},off,n)
        for off,n in [(0,5),(3,2),(4,1),(5,0),(1,MAX),(MAX,0),(MAX,MAX)]:
            self.check_op("Slice",None,off,n)

    def test_borrow(self):
        self.file.write_bytes(b"abc")
        self.src.write_text(self.src.read_text()+"""
pub proc Reuse in [] read [] edit [] fx [fs.read] out Result<U64,IoError>
do
  try buf:Bytes := (Fs.ReadAll ["input" 1048576] [] [])
  let part:Option<Bytes> := (B.Slice 1 1 buf)
give (tag Result<U64,IoError> Ok (add (byteLength buf)
  (match (take part) [Some [p] (byteLength p)] [None [] 0])))
end
""")
        self.command("build",self.src,"again.slb")
        self.assertEqual(self.both(self.src,"again.slb","Reuse"),{"tag":"Ok","values":[4]})

    def test_signature(self):
        for name in OPS:
            d=json.loads(self.command("describe",self.src,"std.bytes."+name))
            self.assertEqual(d["kind"],"op")
            self.assertEqual(d["fx"],[])
            self.assertEqual(d["out"],"Option<Bytes>" if name=="Slice" else "Option<U64>")
            self.assertEqual(d["params"][-1],dict(name="buffer",mode="read",type="Bytes"))
            d["contract"]=json.loads(Path("spec/api/rules.json").read_text())["op"]
            jsonschema.validate(d,json.loads(Path("spec/api/index.schema.json").read_text()))

    def test_invalid_args(self):
        for expr,code in [('(B.At 0 t)','SL-T001'),('(B.At 0 (take buf))','SL-M002'),
                          ('(B.At -1 buf)','SL-T001'),('(B.At buf)','SL-T002')]:
            self.src.write_text("module Probe use std.bytes as B\n"+
                "pub op X in [buf:Bytes t:Text] read [] edit [] fx [] out Option<U64> give "+expr+" end")
            doc=json.loads(self.command("check4","--json",self.src,rc=1))
            self.assertIn(code,[e["code"] for e in doc["diagnostics"]])

    def test_pure_module(self):
        self.src.write_text("module Probe use std.bytes as B\npub op F in [] read [] edit [] fx [] out I32 give 4 end")
        self.command("build",self.src,"pure.slb")
        self.assertEqual(self.command("exec","pure.slb","F"),b"4\n")
        self.assertFalse(self.command("exec","probe.slb","At",0,rc=5))

    def test_short(self):
        for length in range(16):
            self.decode(slas()[:length],"ShortHeader")

    def test_header_errors(self):
        for blob,tag in [(b"FAIL"+slas()[4:],"BadMagic"),(slas(version=2),"BadVersion"),
                         (slas(kind=0),"BadKind"),(slas(kind=4),"BadKind"),
                         (slas(flags=256),"BadFlags"),(slas(ident=0),"BadId")]:
            self.decode(blob,tag)

    def test_lengths(self):
        for n in [0,1,3,2**32-1]:
            self.decode(slas(size=n),"BadLength")
        self.decode(slas()+b"trailing","BadLength")
        self.decode(slas()[:-1],"BadLength")

    def test_payload(self):
        for kind,body in enumerate([b"",bytes(range(256)),b"\0\xff\xfe\x80\0"],1):
            self.decode(slas(body,kind=kind,ident=2**32-1),"Valid",
                        [2**32-1,kind,{"hex":body.hex()}])

    def test_missing(self):
        self.assertEqual(self.both(self.resource,"resource.slb","Inspect","input"),
                         {"tag":"Err","values":[{"code":errno.ENOENT}]})

    def test_app(self):
        self.assertEqual(self.command(*READ,*LOG,"run",cwd=DEMO),b"SLAS accepted\n")
        self.command("build",DEMO/"src/App.sun","app.slb")
        for blob,status in [(slas(),0),(b"",2),(slas(size=4),8)]:
            (self.root/"data/sample.slas").write_bytes(blob)
            line=b"SLAS accepted" if status==0 else b"SLAS rejected"
            self.assertEqual(self.command(*READ,*LOG,"exec","app.slb","Main"),
                             line+b"\n"+str(status).encode()+b"\n")

    def test_verifier(self):
        raw=(self.root/"probe.slb").read_bytes()
        self.assertEqual(raw[:4],b"SLB4")
        layout=Layout(raw)
        at=layout.find(33)
        cut=layout.find(34)
        for offset,word in [(at+4,1),(at+4,struct.unpack_from("<I",raw,cut+4)[0]),
                            (at,41),(cut,33),(at-16+4,0),(at-32+4,1)]:
            body=bytearray(raw[:-32])
            struct.pack_into("<I",body,offset,word)
            (self.root/"bad.slb").write_bytes(body+hashlib.sha256(body).digest())
            self.command("verify","bad.slb",rc=3)
            self.assertFalse(self.command(*READ,"exec","bad.slb","At",0,rc=3))


if __name__=="__main__":
    unittest.main()
