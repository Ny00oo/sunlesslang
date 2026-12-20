"""M4.14 same-descriptor pixel sampling, stability, ownership and verifier tests."""
import errno
import hashlib
import json
import os
from pathlib import Path
import random
import re
import shutil
import struct
import subprocess
import unittest

import jsonschema
from loading import LoaderCase, EXE, READ, DEMO, ready, failed, slas
from texture import color, image
from slb2 import Layout

WRAPPED=Path(".tmp/read-faults").resolve()
MAX=2**64-1

class ReaderCase(LoaderCase):
    def setUp(self):
        super().setUp()
        self.file=self.root/"data/input"
        self.file.write_bytes((DEMO/"data/grid.slas").read_bytes())

    def call(self,name,*args,fault=None,source=False,path="input",rc=0):
        mode=["run",self.src] if source else ["exec","app.slb"]
        env=dict(os.environ,SUNLESS_AUDIT="1",SUNLESS_PROFILE="1")
        if fault:
            env["READ_FAULT"]=fault
        p=subprocess.run([WRAPPED if fault else EXE,*READ,*mode,name,path,*map(str,args)],
                         cwd=self.root,env=env,capture_output=True,timeout=10)
        self.assertEqual(p.returncode,rc,p.stderr[:600])
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        self.stats={k:int(v) for k,v in re.findall(r"(\w+)=(\d+)",p.stderr.decode())}
        self.assertEqual(self.stats["readers_opened"],self.stats["readers_closed"])
        self.assertEqual(self.stats["allocations"],self.stats["releases"])
        self.assertEqual(self.stats["live_bytes"],0)
        if not rc:
            return json.loads(p.stdout)

class Partial(ReaderCase):
    def test_metadata(self):
        for direct in (True,False):
            self.assertEqual(self.call("FileSize",source=direct),dict(tag="Ok",values=[52]))
            self.assertEqual(self.stats["direct_bytes"],0)
            self.assertEqual(self.call("TextureInfo",source=direct),ready(dict(id=42,width=3,height=2)))
            self.assertEqual(self.stats["direct_bytes"],28)
            self.assertEqual(self.stats["readers_opened"],1)

    def test_grid(self):
        raw=self.file.read_bytes()
        for i in range(6):
            for source in (False,True):
                self.assertEqual(self.call("SamplePartial",i%3,i//3,source=source),
                                 color(raw[28+4*i:32+4*i]))
                self.assertEqual(self.stats["direct_bytes"],32)
                self.assertEqual(self.stats["readers_opened"],1)
                self.assertEqual(self.stats["slice_bytes"],0)

    def test_reference(self):
        rng=random.Random(414)
        for w,h in [(1,1),(3,7),(512,1),(1,300),(201,150)]:
            data=bytes(rng.randrange(256) for _ in range(4*w*h))
            self.file.write_bytes(image(w,h,data))
            for x,y in [(0,0),(w-1,h-1),(rng.randrange(w),rng.randrange(h))]:
                self.assertEqual(self.call("Sample",x,y),self.call("SamplePartial",x,y))

    def test_dimensions(self):
        for w,h in [(0,1),(1,0),(2**32-1,2**32-1),(1073741821,1)]:
            self.file.write_bytes(image(w,h))
            self.assertEqual(self.call("SamplePartial",0,0),failed(-13))

    def test_formats(self):
        valid=image(1,1,b"RGBA")
        for blob,code in [(b"",2),(valid[:15],2),(b"FAIL"+valid[4:],3),(slas(version=9),4),
                          (slas(kind=0),5),(slas(flags=1),6),(slas(ident=0),7),
                          (valid+b"x",8),(valid[:-1],8),(slas(),10),(slas(b"x",kind=2),11),
                          (slas(b"BGRA"+bytes(8),kind=2),12),(image(2,1,b"x"),14)]:
            self.file.write_bytes(blob)
            self.assertEqual(self.call("TextureInfo"),failed(-code))
            self.assertEqual(self.call("SamplePartial",0,0),failed(-code))
            self.assertLessEqual(self.stats["direct_bytes"],28)

    def test_bounds(self):
        for x,y in [(3,0),(0,2),(MAX,0),(0,MAX)]:
            self.assertEqual(self.call("SamplePartial",x,y),failed(-15))
            self.assertEqual(self.stats["direct_bytes"],28)

    def test_sparse(self):
        w=1073741820
        with self.file.open("wb") as stream:
            stream.write(slas(struct.pack("<4sII",b"RGBA",w,1),size=12+w*4,kind=2,ident=9))
            stream.seek(28+(w-1)*4)
            stream.write(b"last")
        self.assertGreater(self.file.stat().st_size,2**32)
        self.assertEqual(self.call("FileSize"),dict(tag="Ok",values=[28+4*w]))
        self.assertEqual(self.call("SamplePartial",w-1,0),color(b"last"))
        self.assertEqual(self.stats["direct_bytes"],32)
        self.assertLess(self.stats["peak_bytes"],1024)
        self.assertEqual(self.call("Sample",0,0),failed(errno.EFBIG))

    def test_replace(self):
        (self.file.parent/"replacement").write_bytes(image(3,2,b"next"*6))
        self.assertEqual(self.call("SamplePartial",1,1,fault="swap"),color(bytes([16,32,48,64])))
        self.assertEqual(self.call("SamplePartial",1,1),color(b"next"))

    def test_changed(self):
        for fault in ("touch","truncate"):
            self.assertEqual(self.call("SamplePartial",1,1,fault=fault),failed(errno.ESTALE))
            self.assertEqual(self.stats["direct_bytes"],28)

    def test_failures(self):
        self.assertEqual(self.call("SamplePartial",0,0,path="missing"),failed(errno.ENOENT))
        self.assertEqual(self.call("SamplePartial",0,0,path="../outside"),failed(errno.EACCES))
        (self.file.parent/"link").symlink_to(self.file)
        self.assertEqual(self.call("SamplePartial",0,0,path="link"),failed(errno.ELOOP))
        self.assertEqual(self.call("SamplePartial",0,0,fault="error"),failed(errno.EIO))
        self.assertEqual(self.call("SamplePartial",0,0,fault="initial"),failed(errno.ENOMEM))
        for mode,src in [("run",self.src),("exec","app.slb")]:
            p=self.cli(mode,src,"SamplePartial","input","0","0",rc=5)
            self.assertIn(b"SL-F002",p.stderr)

    def test_trap(self):
        with self.src.open("a") as out:
            out.write("""
pub proc Trap in [path:Text] read [] edit [] fx [fs.read] out Result<I32,IoError>
  do
    try file:FileReader := (F.Open [(take path)] [] [])
  give (tag Result<I32,IoError> Ok (div 1 0))
end
""")
        self.call("Trap",source=True,rc=4)
        self.assertEqual(self.stats["readers_closed"],1)

    def test_ownership(self):
        for text,code in [("op Bad in [f:FileReader] read [] edit [] fx [] out FileReader give f end","SL-M003"),
                          ("op Bad in [] read [f:FileReader] edit [] fx [] out FileReader give (take f) end","SL-M002"),
                          ("op Bad in [f:FileReader] read [] edit [] fx [] out FileReader let g:FileReader := (take f) give (take f) end","SL-M001"),
                          ("proc Bad in [p:Text] read [] edit [] fx [] out Result<FileReader,IoError> do run r:Result<FileReader,IoError> := (F.Open [(take p)] [] []) give (take r) end","SL-F001")]:
            self.src.write_text("module App\nuse std.file as F\n"+text)
            d=json.loads(self.cli("check4","--json",self.src,rc=1).stdout)
            self.assertIn(code,[e["code"] for e in d["diagnostics"]])

    def test_contract(self):
        doc=json.loads(Path("docs/agent/partial.json").read_text())
        for entry in doc["operations"]:
            name=entry["name"] if entry["module"]=="App" else "std.file."+entry["name"]
            d=json.loads(self.cli("describe",self.src,name).stdout)
            self.assertEqual(entry,{k:d[k] for k in entry})
            d["contract"]=json.loads(Path("spec/api/rules.json").read_text())["proc"]
            jsonschema.validate(d,json.loads(Path("spec/api/index.schema.json").read_text()))

    def test_offline(self):
        self.cli("build",self.src,"again.slb")
        self.assertEqual((self.root/"app.slb").read_bytes(),(self.root/"again.slb").read_bytes())
        shutil.rmtree(self.src.parent)
        self.assertEqual(self.cli("verify","app.slb").stdout,b"OK SLB4\n")
        self.assertEqual(self.call("SamplePartial",1,1),color(bytes([16,32,48,64])))

    def test_verifier(self):
        raw=(self.root/"app.slb").read_bytes()
        layout=Layout(raw)
        a,b,c=[layout.find(i) for i in (47,48,49)]
        for offset,n in [(a,48),(b,47),(c,46),(c-16+4,0),(raw.index(b"FileReader")+10,3),
                         (a+4,struct.unpack_from("<I",raw,c+4)[0]),(b+4,1),(c+4,1),(0,0x33424c53)]:
            block=bytearray(raw[:-32])
            struct.pack_into("<I",block,offset,n)
            (self.root/"bad.slb").write_bytes(block+hashlib.sha256(block).digest())
            self.cli("verify","bad.slb",rc=3)

if __name__=="__main__":
    unittest.main()
