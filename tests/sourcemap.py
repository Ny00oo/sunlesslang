"""Compilation, offline resolution, stale inputs and source-map integrity."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT=Path.cwd()
sys.path.insert(0,str(ROOT/"tools"))
import locate
import regress
from regress import compare
VM=compare.VM
DEMO=ROOT/"examples/sourcemap"

class Maps(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.src=self.root/"src"
        shutil.copytree(DEMO,self.src)
        self.target=self.root/"test.slb"
        self.map=self.build(self.src/"App.sun",self.target)
        self.report=regress.run(DEMO/"suite.json",self.target,version=3)

    def build(self,src,dst):
        d=json.loads(subprocess.check_output([VM,"build-map",src,dst]))
        locate.SCHEMA.validate(d)
        self.assertEqual(d["module_sha256"],compare.digest(dst.read_bytes()))
        return d

    def resolve(self,show=True):
        return locate.resolve(self.map,self.target,self.report,self.src,show=show)

    def test_exact(self):
        frames=self.resolve()["cases"][0]["frames"]
        self.assertEqual([(r["file"],r["line"]) for r in frames],[("MathOps.sun",5),("App.sun",6)])
        self.assertEqual(frames[0]["excerpt"],"  give (div total count)")
        self.assertEqual(self.map,json.loads((ROOT/"docs/agent/source-map.json").read_text()))

    def test_hidden(self):
        self.assertNotIn("excerpt",json.dumps(self.resolve(False)))
        self.assertNotIn(str(self.root),json.dumps(self.map))

    def test_same_bytes(self):
        other=self.root/"plain.slb"
        compare.prepare(self.src/"App.sun",other)
        self.assertEqual(self.target.read_bytes(),other.read_bytes())

    def test_stale(self):
        with (self.src/"MathOps.sun").open("a") as out:
            out.write("\n# local changes\n")
        d=self.resolve()
        self.assertFalse(d["verified"])
        self.assertEqual(d["issues"],[dict(file="MathOps.sun",reason="stale")])
        self.assertNotIn("excerpt",json.dumps(d))

    def test_missing(self):
        (self.src/"App.sun").unlink()
        self.assertEqual(self.resolve()["issues"][0]["reason"],"unavailable")

    def test_symlink(self):
        p=self.src/"MathOps.sun"
        p.unlink()
        p.symlink_to(DEMO/"MathOps.sun")
        self.assertFalse(self.resolve()["verified"])

    def test_substitute(self):
        self.target.write_bytes(b"invalid")
        with self.assertRaises(ValueError):
            self.resolve()

    def test_report(self):
        self.report["candidate_sha256"]="0"*64
        with self.assertRaises(ValueError):
            self.resolve()

    def test_frame(self):
        self.report["cases"][0]["candidate"]["failure"]["frames"][0]["line"]+=1
        with self.assertRaises(ValueError):
            self.resolve()

    def test_wrong_owner(self):
        self.map["functions"][0]["source"]=0
        with self.assertRaises(ValueError):
            self.resolve()

    def test_invalid_path(self):
        self.map["sources"][0]["file"]="../App.sun"
        with self.assertRaises(ValueError):
            self.resolve()

    def test_builtin(self):
        src=ROOT/"examples/resource/src"
        d=self.build(src/"App.sun",self.root/"res.slb")
        self.assertTrue(any(m["builtin"] for m in d["sources"]))
        self.assertEqual(locate.sources(d,src)[1],[])

    def test_generic(self):
        d=self.build(ROOT/"examples/records/src/App.sun",self.root/"rec.slb")
        owners=[d["sources"][r["source"]]["file"] for r in d["functions"]
                if r["name"].startswith("Geometry.Add<")]
        self.assertEqual(owners,["Geometry.sun","Geometry.sun"])

if __name__=="__main__":
    unittest.main()
