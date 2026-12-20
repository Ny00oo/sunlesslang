"""ReadRange contract, sparse files, fault injection and SLB4 verification."""
import errno
import hashlib
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile
import unittest

import jsonschema
from slb2 import Layout

EXE=Path(os.environ.get("SUNLESS","./sunless")).resolve()
WRAPPED=Path(".tmp/read-faults").resolve()
SRC=Path("examples/assets/src/App.sun").resolve()
CAP=8388608
MAX=2**64-1


class Ranges(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        (self.root/"data").mkdir()
        self.path=self.root/"data/input"
        self.data=bytes(range(256))*2
        self.path.write_bytes(self.data)
        self.cli("build",SRC,"app.slb")

    def cli(self,*args,rc=0,fault=None,size=None):
        env=dict(os.environ,SUNLESS_AUDIT="1",SUNLESS_PROFILE="1")
        if fault:
            env["READ_FAULT"]=fault
        if size is not None:
            env["STAT_SIZE"]=str(size)
        p=subprocess.run([WRAPPED if fault else EXE,*args],cwd=self.root,capture_output=True,
                         env=env,timeout=10)
        self.assertEqual(p.returncode,rc,(args,p.stderr[:500]))
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        if rc==0 and ("run" in args or "exec" in args):
            self.stats={k:int(v) for k,v in re.findall(r"(\w+)=(\d+)",p.stderr.decode())}
            self.assertEqual(self.stats["live_bytes"],0)
            self.assertEqual(self.stats["allocations"],self.stats["releases"])
            self.assertEqual(self.stats["file_resizes"],0)
            self.assertEqual(self.stats["probe_bytes"],0)
        return p

    def check(self,offset,count,expected,path="input",name="Range",**kw):
        args=[name,path,str(offset),str(count)]
        direct=self.cli("--allow-read","data","run",SRC,*args,**kw)
        saved=self.cli("--allow-read","data","exec","app.slb",*args,**kw)
        self.assertEqual(direct.stdout,saved.stdout)
        if isinstance(expected,bytes):
            value=dict(tag="Ok",values=[{"hex":expected.hex()}])
        elif name=="RangeSize":
            value=dict(tag="Ok",values=[expected])
        else:
            value=dict(tag="Err",values=[{"code":expected}])
        self.assertEqual(json.loads(saved.stdout),value)
        if value["tag"]=="Ok":
            self.assertEqual(self.stats["direct_bytes"],count)

    def test_exact(self):
        for start,count in [(0,0),(0,512),(512,0),(511,1),(255,3),(200,64)]:
            self.check(start,count,self.data[start:start+count])

    def test_random(self):
        rng=random.Random(413)
        for _ in range(24):
            start=rng.randrange(513)
            count=rng.randrange(129)
            self.check(start,count,self.data[start:start+count] if start+count<=512 else errno.ERANGE)

    def test_empty(self):
        self.path.write_bytes(b"")
        self.check(0,0,b"")
        self.check(1,0,errno.ERANGE)
        self.check(0,1,errno.ERANGE)

    def test_bounds(self):
        for off,n,err in [(511,2,errno.ERANGE),(512,1,errno.ERANGE),(513,0,errno.ERANGE),
                          (2**63-1,2,errno.ERANGE),(2**63,0,errno.EOVERFLOW),
                          (MAX,1,errno.EOVERFLOW),(0,MAX,errno.EFBIG),(MAX,MAX,errno.EFBIG)]:
            self.check(off,n,err)
            self.assertEqual(self.stats["direct_bytes"],0)

    def test_sparse(self):
        off=2**32+327
        with self.path.open("wb") as stream:
            stream.seek(off)
            stream.write(b"\xff\x00range")
        self.check(off-2,9,b"\0\0\xff\x00range")
        self.assertLess(self.stats["peak_bytes"],1024)
        self.check(off+7,0,b"")
        self.check(off+7,1,errno.ERANGE)

    def test_limit(self):
        with self.path.open("wb") as stream:
            stream.truncate(CAP+10)
        self.check(10,CAP,CAP,name="RangeSize")
        self.assertLess(self.stats["peak_bytes"],CAP+1024)
        self.check(0,CAP+1,errno.EFBIG)

    def test_permission(self):
        for command,src in [("run",SRC),("exec","app.slb")]:
            p=self.cli("--allow","console.write",command,src,"Range","input","0","0",rc=5)
            self.assertIn(b"SL-F002",p.stderr)
            self.assertFalse(p.stdout)

    def test_paths(self):
        (self.root/"outside").write_bytes(b"abc")
        (self.root/"data/link").symlink_to(self.root/"outside")
        (self.root/"data/dir").mkdir()
        for path,err in [("missing",errno.ENOENT),("../outside",errno.EACCES),("link",errno.ELOOP),
                         ("dir",errno.EINVAL),(str(self.path),errno.EACCES)]:
            self.check(0,0,err,path=path)

    def test_short_and_interrupt(self):
        for fault in ("short","interrupt"):
            self.check(51,37,self.data[51:88],fault=fault)

    def test_premature_eof(self):
        self.check(508,6,errno.ERANGE,fault="stale",size=514)
        self.assertEqual(self.stats["direct_bytes"],4)

    def test_io_and_memory_errors(self):
        self.check(8,10,errno.EIO,fault="error")
        self.assertEqual(self.stats["direct_bytes"],2)
        self.check(8,10,errno.ENOMEM,fault="initial")
        self.assertEqual(self.stats["direct_bytes"],0)

    def test_header(self):
        self.path.write_bytes(Path("examples/resource/data/grid.slas").read_bytes())
        self.check(16,12,struct.pack("<4sII",b"RGBA",3,2))
        self.check(44,4,bytes([16,32,48,64]))

    def test_contract(self):
        d=json.loads(self.cli("describe",SRC,"std.fs.ReadRange").stdout)
        doc=json.loads(Path("docs/agent/ranges.json").read_text())
        self.assertEqual(doc["signature"],{k:v for k,v in d.items() if k!="snapshotId"})
        self.assertEqual(doc["maxCount"],CAP)
        self.assertEqual(doc["opcode"],46)
        d["contract"]=json.loads(Path("spec/api/rules.json").read_text())["proc"]
        jsonschema.validate(d,json.loads(Path("spec/api/index.schema.json").read_text()))

    def test_static(self):
        src=self.root/"Bad.sun"
        body="""module Bad
use std.fs as Fs
pub proc Test in [path:Text] read [] edit [] fx [fs.read] out Result<Bytes,IoError>
  do
    run r:Result<Bytes,IoError> := (Fs.ReadRange [(take path) 0 1] [] [])
  give (take r)
end"""
        for old,new,code in [("[fs.read]","[]","SL-F001"),("(take path)","path","SL-M003"),
                             ("0 1","true 1","SL-T001")]:
            src.write_text(body.replace(old,new))
            d=json.loads(self.cli("check4","--json",src,rc=1).stdout)
            self.assertIn(code,[e["code"] for e in d["diagnostics"]])

    def test_verifier(self):
        raw=(self.root/"app.slb").read_bytes()
        table=Layout(raw)
        pos=table.find(46)
        for at,word in [(pos,32),(pos+4,1),(pos-16+4,0),(table.find(32),46),
                        (table.effects[1],0),(0,0x33424c53)]:
            buf=bytearray(raw[:-32])
            struct.pack_into("<I",buf,at,word)
            (self.root/"bad.slb").write_bytes(buf+hashlib.sha256(buf).digest())
            self.cli("verify","bad.slb",rc=3)
            self.assertFalse(self.cli("--allow-read","data","exec","bad.slb","Range","input","0","1",rc=3).stdout)

if __name__=="__main__":
    unittest.main()
