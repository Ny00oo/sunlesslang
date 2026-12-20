"""M4.9 compare the typed SLAS loader against independently encoded files."""
import errno
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

import jsonschema
from bytes_ops import EXE, DEMO, READ, LOG, slas


def failed(code):
    return {"tag":"Failed","values":[code]}


def ready(item):
    return {"tag":"Ready","values":[item]}


class LoaderCase(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name).resolve()
        self.src=self.root/"src/App.sun"
        shutil.copytree(DEMO/"src",self.src.parent)
        (self.root/"data").mkdir()
        self.file=self.root/"data/sample.slas"
        self.cli("build",self.src,"app.slb")

    def cli(self,*args,rc=0):
        p=subprocess.run([EXE,*args],cwd=self.root,capture_output=True,timeout=10,
                         env=dict(os.environ,SUNLESS_AUDIT="1"))
        self.assertEqual(p.returncode,rc,(args,p.stdout[:150],p.stderr[:500]))
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        if rc==0 and ("run" in args or "exec" in args):
            m=re.search(rb"allocations=(\d+) releases=(\d+) live_bytes=(\d+)",p.stderr)
            self.assertIsNotNone(m,p.stderr[:300])
            self.assertEqual(m[1],m[2])
            self.assertEqual(m[3],b"0")
        return p

    def both(self,name="Load",path="sample.slas"):
        a=self.cli(*READ,"run",self.src,name,path)
        b=self.cli(*READ,"exec","app.slb",name,path)
        self.assertEqual(a.stdout,b.stdout)
        return json.loads(a.stdout)

class Loading(LoaderCase):
    def test_sample(self):
        shutil.copyfile(DEMO/"data/sample.slas",self.file)
        payload={"hex":"534c00ff80000a01"}
        self.assertEqual(self.both(),ready(dict(tag="Blob",values=[16909060,1,payload])))
        self.assertEqual(self.both("ReadPayload"),ready(payload))

    def test_binary(self):
        for kind,body in enumerate([b"",bytes(range(256)),b"\0\xffSLAS\0"],1):
            self.file.write_bytes(slas(body,kind=kind,ident=2**32-1))
            self.assertEqual(self.both(),ready(dict(tag="Blob",values=[2**32-1,kind,{"hex":body.hex()}])))
            self.assertEqual(self.both("ReadPayload"),ready({"hex":body.hex()}))

    def test_short(self):
        for length in range(16):
            self.file.write_bytes(slas()[:length])
            self.assertEqual(self.both(),failed(-2))

    def test_format(self):
        for code,blob in [(-3,b"FAIL"+slas()[4:]),(-4,slas(version=0)),(-5,slas(kind=4)),
                          (-6,slas(flags=256)),(-7,slas(ident=0)),(-8,slas(size=2**32-1)),
                          (-8,slas()+b"x"),(-8,slas()[:-1])]:
            self.file.write_bytes(blob)
            self.assertEqual(self.both(),failed(code))
            self.assertEqual(self.both("ReadPayload"),failed(code))

    def test_priority(self):
        self.file.write_bytes(slas(version=2,kind=0,flags=1,size=42,ident=0))
        self.assertEqual(self.both(),failed(-4))

    def test_missing(self):
        for name in ["Load","ReadPayload"]:
            self.assertEqual(self.both(name),failed(errno.ENOENT))

    def test_bounds(self):
        body=b"\xff"*(1048576-16)
        self.file.write_bytes(slas(body))
        self.assertEqual(self.both("ReadPayload"),ready({"hex":body.hex()}))
        self.file.write_bytes(slas(body+b"!"))
        self.assertEqual(self.both(),failed(errno.EFBIG))

    def test_paths(self):
        outside=self.root/"outside"
        outside.write_bytes(slas())
        self.file.symlink_to(outside)
        self.assertEqual(self.both(),failed(errno.ELOOP))
        for path in ["../outside",str(outside),"./sample.slas"]:
            self.assertEqual(self.both(path=path),failed(errno.EACCES))

    def test_denied(self):
        self.file.write_bytes(slas())
        for mode,source in [("run",self.src),("exec","app.slb")]:
            for name in ["Load","ReadPayload"]:
                p=self.cli(*LOG,mode,source,name,"sample.slas",rc=5)
                self.assertIn(b"SL-F002",p.stderr)
                self.assertEqual(p.stdout,b"")

    def test_standalone(self):
        self.file.write_bytes(slas(b"abc"))
        self.cli("build",self.src,"again.slb")
        self.assertEqual((self.root/"again.slb").read_bytes(),(self.root/"app.slb").read_bytes())
        shutil.rmtree(self.src.parent)
        self.assertEqual(self.cli("verify","app.slb").stdout,b"OK SLB4\n")
        p=self.cli(*READ,"exec","app.slb","ReadPayload","sample.slas")
        self.assertEqual(json.loads(p.stdout),ready({"hex":"616263"}))

    def test_status(self):
        for blob,status in [(None,1),(b"",2),(b"FAIL"+slas()[4:],3),(slas(version=2),4),
                            (slas(kind=0),5),(slas(flags=1),6),(slas(ident=0),7),(slas(size=3),8),(slas(),0)]:
            if blob is not None:
                self.file.write_bytes(blob)
            line=b"SLAS rejected" if status else b"SLAS accepted"
            self.assertEqual(self.cli(*READ,*LOG,"exec","app.slb","Main").stdout,
                             line+b"\n"+str(status).encode()+b"\n")

    def test_metadata(self):
        graph=json.loads(self.cli("graph",self.src).stdout)
        jsonschema.validate(graph,json.loads(Path("spec/api/graph.schema.json").read_text()))
        t,=graph["variantTemplates"]
        self.assertEqual(t["name"],"State")
        self.assertEqual({i["name"]:i["copy"] for i in t["instances"]},
                         {"Loading.State<Asset.Asset>":False,"Loading.State<Bytes>":False,
                          "Loading.State<Texture.Texture>":False,"Loading.State<Texture.Color>":True,
                          "Loading.State<Partial.Info>":True,"Loading.State<Texture.Triple>":True})
        for name,arg in [("Load","Asset.Asset"),("ReadPayload","Bytes")]:
            d=json.loads(self.cli("describe",self.src,name).stdout)
            self.assertEqual(d["fx"],["fs.read"])
            self.assertEqual(d["out"],f"Loading.State<{arg}>")
            self.assertFalse(d["layouts"][d["out"]]["copy"])

    def test_pending(self):
        with self.src.open("a") as out:
            out.write("\npub op Wait in [] read [] edit [] fx [] out L.State<Bytes> "
                      "give (A.Payload (tag L.State<A.Asset> Pending)) end\n")
        self.cli("build",self.src,"wait.slb")
        self.assertEqual(json.loads(self.cli("exec","wait.slb","Wait").stdout),dict(tag="Pending",values=[]))

    def test_double_move(self):
        s=self.src.read_text().replace("  give (A.Payload", "    let prior:L.State<Bytes> := (A.Payload (take state))\n  give (A.Payload")
        self.src.write_text(s)
        d=json.loads(self.cli("check4","--json",self.src,rc=1).stdout)
        self.assertIn("SL-M001",[e["code"] for e in d["diagnostics"]])

    def test_agent_contract(self):
        doc=json.loads(Path("docs/agent/loading.json").read_text())
        spec=json.loads(Path(doc["spec"]).read_text())
        self.assertEqual(doc["maxFileBytes"],spec["inspectLimitBytes"])
        self.assertEqual(doc["failure"]["negative"],{str(-i):n for i,n in enumerate(spec["validationOrder"],2)})
        for entry in doc["operations"]:
            d=json.loads(self.cli("describe",self.src,entry["name"]).stdout)
            self.assertEqual(entry,{k:d[k] for k in entry})

    def test_shared_contract(self):
        self.assertEqual((DEMO/"src/Loading.sun").read_bytes(),
                         Path("examples/variants/src/Loading.sun").read_bytes())

if __name__=="__main__":
    unittest.main()
