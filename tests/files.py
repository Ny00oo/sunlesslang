"""M4.4 binary files, capabilities and SLB4 type/permission checks."""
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
from slb2 import Layout

exe=Path(os.getenv("SUNLESS","./sunless")).resolve()
demo=Path("examples/assets").resolve()
source=(demo/"src/Assets.sun").read_text()
grant=["--allow-read","data"]
console=["--allow","console.write"]


class Assets(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.src=self.root/"Assets.sun"
        self.src.write_text(source)
        self.data=self.root/"data"
        self.data.mkdir()
        self.file=self.data/"asset"
        self.file.write_bytes(b"\x00\xff\x80ab\0")
        self.cli("build",self.src,"library.slb")

    def cli(self,*args,rc=0,cwd=None):
        p=subprocess.run([exe,*args],cwd=cwd or self.root,env=dict(os.environ,SUNLESS_AUDIT="1"),
                         capture_output=True,timeout=8)
        self.assertEqual(p.returncode,rc,(args,p.stdout[:300],p.stderr[:500]))
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        if b"allocations=" in p.stderr:
            self.assertIn(b"live_bytes=0",p.stderr)
        return p

    def result(self,*args):
        direct=self.cli(*grant,"run",self.src,*args)
        saved=self.cli(*grant,"exec","library.slb",*args)
        self.assertEqual(direct.stdout,saved.stdout)
        return json.loads(saved.stdout)

    def err(self,actual,code=None):
        self.assertEqual(actual["tag"],"Err")
        self.assertEqual(len(actual["values"]),1)
        self.assertEqual(set(actual["values"][0]),{"code"})
        if code is not None:
            self.assertEqual(actual["values"][0]["code"],code)

    def diagnostic(self,body,code):
        self.src.write_text(body)
        d=json.loads(self.cli("check4","--json",self.src,rc=1).stdout)
        jsonschema.validate(d,json.loads(Path("spec/diagnostics/report.schema.json").read_text()))
        self.assertEqual(d["diagnostics"][0]["code"],code,d)
        return d["diagnostics"][0]

    def test_m4_01(self):
        d=self.diagnostic(source.replace("fx [fs.read]","fx []",1),"SL-F001")
        self.assertEqual(d["expected"],"fs.read")
        self.assertEqual(d["related"]["source"],"std/fs.sun")

    def test_m4_02(self):
        self.file.write_bytes(b"x"*1048576)
        self.assertEqual(self.result("Size","asset"),{"tag":"Ok","values":[1048576]})
        with self.file.open("ab") as f:
            f.write(b"x")
        self.err(self.result("Size","asset"),errno.EFBIG)

    def test_bytes(self):
        self.assertEqual(self.result("Load","asset","6"),{"tag":"Ok","values":[{"hex":"00ff80616200"}]})
        self.assertEqual(self.result("Size","asset")["values"],[6])
        self.err(self.result("Load","asset","5"),errno.EFBIG)

    def test_empty(self):
        self.file.write_bytes(b"")
        self.assertEqual(self.result("Load","asset","0")["values"],[{"hex":""}])
        self.file.write_bytes(b"\x00")
        self.err(self.result("Load","asset","0"),errno.EFBIG)

    def test_equality(self):
        b=self.data/"second"
        b.write_bytes(self.file.read_bytes())
        self.assertEqual(self.result("Same","asset","second")["values"],[True])
        b.write_bytes(b"\x00\xff\x80ab1")
        self.assertEqual(self.result("Same","asset","second")["values"],[False])
        b.unlink()
        self.err(self.result("Same","asset","second"),errno.ENOENT)

    def test_ceiling(self):
        with self.file.open("wb") as f:
            f.truncate(8*1024*1024+1)
        self.err(self.result("Load","asset",str(2**64-1)),errno.EFBIG)

    def test_paths(self):
        (self.root/"private").write_bytes(b"private")
        for path in ["../private","asset/../private","./asset","asset/","",str(self.file),"a//b"]:
            self.err(self.result("Size",path),errno.EACCES)

    def test_nested(self):
        (self.data/"árvíz").mkdir()
        self.file.rename(self.data/"árvíz/🌑.bin")
        self.assertEqual(self.result("Size","árvíz/🌑.bin")["values"],[6])

    def test_links(self):
        (self.data/"redirect").symlink_to(self.src)
        (self.data/"parent").symlink_to(self.root)
        for path in ["redirect","parent/Assets.sun"]:
            self.err(self.result("Size",path),errno.ELOOP)

    def test_special(self):
        os.mkfifo(self.data/"pipe")
        (self.data/"folder").mkdir()
        for path in ["pipe","folder"]:
            self.err(self.result("Size",path),errno.EINVAL)

    def test_deny(self):
        for cmd in [["run",self.src],["exec","library.slb"]]:
            p=self.cli(*console,*cmd,"Size","asset",rc=5)
            self.assertEqual(p.stdout,b"")
            self.assertIn(b"SL-F002 host denied fs.read",p.stderr)
        self.cli("--allow","fs.read","run",self.src,"Size","asset",rc=2)
        self.cli("--allow-read","missing","exec","library.slb","Size","asset",rc=2)

    def test_application(self):
        self.assertEqual(self.cli(*grant,*console,"run",cwd=demo).stdout,b"Asset size OK\n")
        for flags in [grant,console,[]]:
            self.assertFalse(self.cli(*flags,"run",cwd=demo,rc=5).stdout)
        info=json.loads(self.cli("project","--json",cwd=demo).stdout)
        self.assertEqual(info["entryEffects"],["console.write","fs.read"])
        self.assertEqual(self.cli(*console,"--allow-read","../data","run",cwd=demo/"src").stdout,b"Asset size OK\n")

    def test_offline(self):
        self.src.unlink()
        self.assertEqual(self.cli("verify","library.slb").stdout,b"OK SLB4\n")
        self.assertEqual(json.loads(self.cli(*grant,"exec","library.slb","Size","asset").stdout)["values"],[6])
        self.cli("exec","library.slb","Size","asset",rc=5)

    def test_contract(self):
        info=json.loads(self.cli("describe",self.src,"std.fs.ReadAll").stdout)
        self.assertEqual(info["fx"],["fs.read"])
        self.assertEqual(info["layouts"]["Bytes"],dict(kind="bytes",copy=False,arms=[]))
        info["contract"]=json.loads(Path("spec/api/rules.json").read_text())["proc"]
        jsonschema.validate(info,json.loads(Path("spec/api/index.schema.json").read_text()))

    def test_effects(self):
        self.diagnostic(source.replace("[fs.read]","[fs.read fs.read]",1),"SL-F001")
        d=self.diagnostic(source.replace("[fs.read]","[console.write]",1),"SL-F001")
        self.assertEqual(d["expected"],"fs.read")
        self.diagnostic(source.replace("(take path)","path",1),"SL-M003")

    def test_binary_ownership(self):
        self.diagnostic("module Assets\npub op F in [a:Bytes] read [] edit [] fx [] out Bytes give a end","SL-M003")
        self.diagnostic("module Assets\npub op F in [a:Bytes] read [] edit [] fx [] out Bytes let b:Bytes := (take a) give (take a) end","SL-M001")

    def test_mask_and_type(self):
        raw=(self.root/"library.slb").read_bytes()
        self.assertEqual(raw[:4],b"SLB4")
        l=Layout(raw)
        binary=raw.index(b"Bytes")+5
        for offset,value in [(l.effects[0],1),(l.effects[1],0),(l.effects[0],4),
                             (l.find(32)+4,1),(binary,0),(binary+4,1),(0,0x33424c53)]:
            payload=bytearray(raw[:-32])
            struct.pack_into("<I",payload,offset,value)
            (self.root/"bad.slb").write_bytes(payload+hashlib.sha256(payload).digest())
            self.cli("verify","bad.slb",rc=3)
            self.assertFalse(self.cli(*grant,"exec","bad.slb","Size","asset",rc=3).stdout)

if __name__=="__main__":
    unittest.main()
