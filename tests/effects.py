"""M4.3 effects, host I/O, UTF-8 and SLB3 verification."""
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

exe = Path(os.getenv("SUNLESS","./sunless")).resolve()
hello = Path("examples/hello").resolve()
example = (hello/"src/App.sun").read_text()
allow = ["--allow","console.write"]


class Effects(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.src = self.root/"App.sun"
        self.src.write_text(example)

    def cli(self, *args, rc=0, cwd=None, out=subprocess.PIPE):
        p = subprocess.run([exe,*args], cwd=cwd or self.root, timeout=6,
                           stdout=out, stderr=subprocess.PIPE,
                           env=dict(os.environ,SUNLESS_AUDIT="1"))
        self.assertEqual(p.returncode,rc,(args,p.stdout,p.stderr))
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        if b"allocations=" in p.stderr:
            self.assertIn(b"live_bytes=0",p.stderr)
        return p

    def error(self, source, code="SL-F001"):
        self.src.write_text(source)
        d=json.loads(self.cli("check4","--json",self.src,rc=1).stdout)
        jsonschema.validate(d,json.loads(Path("spec/diagnostics/report.schema.json").read_text()))
        self.assertEqual(d["diagnostics"][0]["code"],code,d)
        return d["diagnostics"][0]

    def test_project(self):
        info=json.loads(self.cli("project","--json",cwd=hello).stdout)
        self.assertEqual(info["entryEffects"],["console.write"])
        self.assertTrue(info["graph"]["modules"][0]["builtin"])
        self.assertEqual(self.cli(*allow,"run",cwd=hello).stdout,b"Sunless Engine\n")

    def test_default_deny(self):
        for args,cwd in [(("run",),hello),(("run",self.src,"Main"),self.root)]:
            p=self.cli(*args,cwd=cwd,rc=5)
            self.assertFalse(p.stdout)
            self.assertIn(b"SL-F002",p.stderr)
        self.cli("--allow","all","run",cwd=hello,rc=2)

    def test_offline(self):
        self.cli("build",self.src,"demo.slb")
        self.src.unlink()
        self.assertEqual(self.cli("verify","demo.slb").stdout,b"OK SLB3\n")
        self.assertFalse(self.cli("exec","demo.slb","Main",rc=5).stdout)
        self.assertEqual(self.cli(*allow,"exec","demo.slb","Main").stdout,b"Sunless Engine\n0\n")

    def test_missing(self):
        d=self.error(example.replace("[console.write]","[]"))
        self.assertEqual(d["related"]["source"],"std/console.sun")
        self.assertEqual(d["expected"],"console.write")

    def test_indirect(self):
        (self.root/"Log.sun").write_text(example.replace("module App","module Log"))
        src="""module App
use Log as L
pub proc Main in [] read [] edit [] fx [] out I32
do run status:I32 := (L.Main [] [] [])
give status end"""
        self.assertEqual(self.error(src)["related"]["source"],"Log.sun")
        self.src.write_text(src.replace("fx []","fx [console.write]"))
        self.cli("run",self.src,"Main",rc=5)
        self.assertEqual(self.cli(*allow,"run",self.src,"Main").stdout,b"Sunless Engine\n0\n")

    def test_effect_syntax(self):
        for value in ["console.write console.write","console.read","fs.write"]:
            self.error(example.replace("console.write",value))
        self.error("module App\npub op F in [] read [] edit [] fx [console.write] out I32 give 1 end")

    def test_unused(self):
        self.src.write_text("module App pub proc Main in [] read [] edit [] fx [console.write] out I32 do give 0 end")
        d=json.loads(self.cli("check4","--json",self.src).stdout)
        jsonschema.validate(d,json.loads(Path("spec/diagnostics/report.schema.json").read_text()))
        self.assertTrue(d["ok"])
        self.assertEqual(d["warnings"][0]["code"],"SL-F003")
        self.cli("run",self.src,"Main",rc=5)
        self.assertEqual(self.cli(*allow,"run",self.src,"Main").stdout,b"0\n")

    def test_pure_entry(self):
        self.src.write_text(example+"\npub op Pure in [] read [] edit [] fx [] out I32 give 4 end")
        self.cli("build",self.src,"mixed.slb")
        self.assertEqual(self.cli("exec","mixed.slb","Pure").stdout,b"4\n")
        self.cli("exec","mixed.slb","Main",rc=5)

    def test_bad_argument(self):
        self.error(example.replace('"Sunless Engine\\n"',"false"),"SL-T001")

    def test_unhandled(self):
        self.error(example.split("  give")[0]+"  give 0 end","SL-T004")

    def test_context(self):
        d=json.loads(self.cli("describe",self.src,"std.console.Write").stdout)
        self.assertEqual(d["fx"],["console.write"])
        self.assertEqual(d["out"],"Result<Unit,IoError>")
        self.assertEqual(d["layouts"]["IoError"]["arms"][0]["fields"][0]["name"],"code")
        d["contract"]=json.loads(Path("spec/api/rules.json").read_text())["proc"]
        jsonschema.validate(d,json.loads(Path("spec/api/index.schema.json").read_text()))

    def test_text(self):
        self.src.write_text("""module App
use std.text as S
pub op Size in [v:Text] read [] edit [] fx [] out U64 give (S.ByteLength v) end
pub op Empty in [v:Text] read [] edit [] fx [] out Bool give (S.IsEmpty v) end
pub op Same in [x:Text y:Text] read [] edit [] fx [] out Bool give (S.Equal x y) end
""")
        self.cli("build",self.src,"text.slb")
        self.assertEqual(self.cli("verify","text.slb").stdout,b"OK SLB2\n")
        for args,expected in [(("Size","é🌑"),b"6"),(("Empty",""),b"true"),
                              (("Same","é","e"),b"false"),(("Same","é","é"),b"true")]:
            for cmd in [("run",self.src),("exec","text.slb")]:
                self.assertEqual(self.cli(*cmd,*args).stdout,expected+b"\n")

    def test_utf8(self):
        self.src.write_text(example.replace("Sunless Engine\\n","árvíz 🌑"))
        self.assertEqual(self.cli(*allow,"run",self.src,"Main").stdout,"árvíz 🌑0\n".encode())

    def test_standard_precedence(self):
        (self.root/"std").mkdir()
        (self.root/"std/console.sun").write_text("invalid")
        self.cli("check4",self.src)
        self.cli("run",self.src,"Main",rc=5)

    @unittest.skipUnless(Path("/dev/full").exists(),"requires Linux full device")
    def test_io_error(self):
        with open("/dev/full","wb") as out:
            self.cli(*allow,"run",cwd=hello,rc=1,out=out)
            (self.root/"Sunless.project").write_text((hello/"Sunless.project").read_text().replace("source src","source ."))
            self.src.write_text(example.replace("[reason] 1","[reason] (get reason code)"))
            import errno
            self.cli(*allow,"run",rc=errno.ENOSPC,out=out)

    def test_masks(self):
        self.cli("build",self.src,"demo.slb")
        raw=(self.root/"demo.slb").read_bytes()
        self.assertEqual(raw[:4],b"SLB3")
        layout=Layout(raw)
        self.assertEqual(len(layout.effects),2)
        host,caller=layout.effects
        for offset,value in [(caller,0),(host,0),(caller,2),(layout.find(31)+4,1)]:
            body=bytearray(raw[:-32])
            struct.pack_into("<I",body,offset,value)
            (self.root/"bad.slb").write_bytes(body+hashlib.sha256(body).digest())
            self.cli("verify","bad.slb",rc=3)
            self.assertFalse(self.cli(*allow,"exec","bad.slb","Main",rc=3).stdout)

if __name__=="__main__":
    unittest.main()
