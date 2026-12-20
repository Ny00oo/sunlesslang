"""VM profile v1. Compare exact bytecode counts, limits and CLI behavior."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
import jsonschema

ROOT=Path.cwd()
EXE=Path(os.environ.get("SUNLESS","./sunless")).resolve()
SCHEMA=json.loads(Path("spec/profile/v1.schema.json").read_text())
NESTED="""module Check
op Leaf in [] read [] edit [] fx [] out I32 give 7 end
op Twice in [] read [] edit [] fx [] out I32 give (add (Leaf) (Leaf)) end
op Top in [] read [] edit [] fx [] out I32 give (Twice) end
"""

class Profile(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name)
        self.src=self.root/"sample.sun"
        self.src.write_text(NESTED)

    def cli(self,*args,mode="json",status=0,cwd=None,audit=False):
        env=dict(os.environ)
        for key in ["SUNLESS_PROFILE","SUNLESS_AUDIT"]:
            env.pop(key,None)
        if mode: env["SUNLESS_PROFILE"]=mode
        if audit: env["SUNLESS_AUDIT"]="1"
        p=subprocess.run([EXE,*args],text=True,cwd=cwd or self.root,env=env,
                         capture_output=True,timeout=12)
        self.assertEqual(p.returncode,status,p.stderr[:500])
        self.assertNotIn("Sanitizer",p.stderr)
        self.assertNotIn("runtime error:",p.stderr)
        return p

    def report(self,*args,**kw):
        p=self.cli(*args,**kw)
        lines=p.stderr.splitlines()
        d=json.loads(lines[-1])
        jsonschema.validate(d,SCHEMA)
        if not d["trapped"]: self.assertEqual(len(lines),1)
        self.assertEqual(d["status"],p.returncode)
        rows=d["functions"]
        self.assertEqual(len({r["name"] for r in rows}),len(rows))
        self.assertEqual(sum(r["entries"] for r in rows),1+d["calls"])
        self.assertEqual(sum(r["instructions"] for r in rows),d["instructions"])
        self.assertEqual(d["memory"]["live_bytes"],0)
        self.assertEqual(d["memory"]["allocations"],d["memory"]["releases"])
        self.assertEqual(d["files"]["readers_opened"],d["files"]["readers_closed"])
        return d,p.stdout

    def test_exact(self):
        d,out=self.report("run",self.src,"Top")
        self.assertEqual(out,"14\n")
        self.assertEqual((d["instructions"],d["calls"],d["max_depth"]),(10,3,3))
        self.assertEqual({r["name"]:(r["entries"],r["instructions"]) for r in d["functions"]},
                         {"Leaf":(2,4),"Top":(1,2),"Twice":(1,4)})

    def test_leaf(self):
        d,_=self.report("run",self.src,"Leaf")
        self.assertEqual((len(d["functions"]),d["calls"],d["max_depth"]),(1,0,1))

    def test_source_free(self):
        direct=self.report("run",self.src,"Top")
        self.assertFalse(self.cli("build",self.src,"app.slb").stderr)
        self.src.unlink()
        self.assertEqual(self.report("exec","app.slb","Top"),direct)

    def test_default(self):
        p=self.cli("run",self.src,"Top",mode=None)
        self.assertEqual((p.stdout,p.stderr),("14\n",""))

    def test_text(self):
        p=self.cli("run",self.src,"Top",mode="1",audit=True)
        for text in ["instructions=10 calls=3 max_depth=3","live_bytes=0","read_at_calls=0"]:
            self.assertIn(text,p.stderr)

    def test_preflight(self):
        self.assertNotIn("sunless.vm.profile",self.cli("run",self.src,"Unknown",status=2).stderr)
        self.assertNotIn("sunless.vm.profile",self.cli("run",ROOT/"examples/resource/src/App.sun",
            "SampleRow","grid.slas","1","2","0","2",status=5).stderr)

    def test_divide(self):
        self.src.write_text(NESTED.replace("give 7","give (div 7 0)"))
        d,_=self.report("run",self.src,"Top",status=4)
        self.assertTrue(d["trapped"])
        self.assertEqual((d["instructions"],d["calls"],d["max_depth"]),(5,2,3))

    def test_depth(self):
        self.src.write_text(NESTED.replace("give 7","give (Leaf)"))
        d,_=self.report("run",self.src,"Leaf",status=4)
        self.assertTrue(d["trapped"])
        self.assertEqual((d["instructions"],d["calls"],d["max_depth"]),(128,127,128))

    def test_budget(self):
        self.src.write_text("module Check\nproc F in [] read [] edit [] fx [] out I32 do while true do end give 0 end\n")
        d,_=self.report("run",self.src,"F",status=4)
        self.assertTrue(d["trapped"])
        self.assertEqual(d["instructions"],1000000)

    def test_resource(self):
        folder=ROOT/"examples/resource"
        d,out=self.report("--allow-read",folder/"data","run",folder/"src/App.sun",
                          "SampleBalanced","grid.slas","1","2","0","2",audit=True)
        self.assertEqual(json.loads(out)["tag"],"Ready")
        self.assertEqual(d["files"]["readers_opened"],1)
        self.assertEqual(d["files"]["direct_bytes"],40)
        self.assertEqual(d["files"]["read_at_calls"],2)
        self.assertEqual(d["memory"]["views"],1)

    def test_main(self):
        cwd=ROOT/"examples/hello"
        args=["--allow","console.write","run"]
        d,out=self.report(*args,cwd=cwd)
        self.assertEqual(out,self.cli(*args,cwd=cwd,mode=None).stdout)
        self.assertEqual(d["entry"],"Main")

if __name__=="__main__":
    unittest.main()
