"""Call traces in opt-in VM v2 and regression v3 reports."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

import jsonschema
ROOT=Path.cwd()
sys.path.insert(0,str(ROOT/"tools"))
import regress
from regress import compare
DEMO=ROOT/"examples/trace"
EXE=compare.VM


class Trace(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name)
        self.src=self.root/"Ratio.sun"
        shutil.copyfile(DEMO/"Ratio.sun",self.src)

    def cli(self,*args,mode="json-v2",rc=4):
        p=subprocess.run([EXE,*args],capture_output=True,timeout=15,
                         env=dict(os.environ,SUNLESS_PROFILE=mode,SUNLESS_AUDIT="1"))
        self.assertEqual(p.returncode,rc,p.stderr[:500])
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        lines=p.stderr.splitlines()
        d=json.loads(lines[-1])
        compare.validate(d,d["entry"],rc,trace=mode=="json-v2")
        if mode=="json-v2" and d["trapped"]:
            f=d["failure"]
            self.assertEqual(f["code"],lines[0].decode().split()[0])
            self.assertEqual([f'  at {x["function"]} {x["line"]}:{x["column"]}'.encode()
                              for x in f["frames"]],lines[1:-1])
        return d,p.stdout

    def test_positions(self):
        d,_=self.cli("run",self.src,"Score","0")
        self.assertEqual(d["failure"]["frames"],[
            dict(function="Divide",pc=2,line=5,column=9),
            dict(function="Average",pc=6,line=10,column=9),
            dict(function="Score",pc=9,line=15,column=9)])
        self.assertEqual(d["failure"]["instructions"],8)

    def test_offline(self):
        direct=self.cli("run",self.src,"Score","0")
        artifact=self.root/"app.slb"
        subprocess.run([EXE,"build",self.src,artifact],check=True)
        self.src.unlink()
        self.assertEqual(self.cli("exec",artifact,"Score","0"),direct)

    def test_success(self):
        d,out=self.cli("run",self.src,"Score","2",rc=0)
        self.assertIsNone(d["failure"])
        self.assertEqual(out,b"42\n")

    def test_legacy(self):
        for arg,status in [("2",0),("0",4)]:
            old,out=self.cli("run",self.src,"Score",arg,mode="json",rc=status)
            new,out2=self.cli("run",self.src,"Score",arg,rc=status)
            del new["failure"]
            new["schema"]=old["schema"]
            self.assertEqual((new,out2),(old,out))

    def test_recursion(self):
        self.src.write_text("module Ratio\nop F in [] read [] edit [] fx [] out I32 give (F) end")
        d,_=self.cli("run",self.src,"F")
        self.assertEqual(d["failure"]["code"],"SL-R004")
        self.assertEqual(len(d["failure"]["frames"]),128)
        self.assertEqual(d["calls"],127)

    def test_budget(self):
        self.src.write_text("module Ratio\nproc F in [] read [] edit [] fx [] out I32 do while true do end give 0 end")
        d,_=self.cli("run",self.src,"F")
        self.assertEqual(d["failure"]["code"],"SL-R003")
        self.assertEqual(d["failure"]["instructions"],1000000)

    def test_unwound(self):
        self.src.write_text(self.src.read_text().replace("(Average count)","(div (Average count) 0)"))
        d,_=self.cli("run",self.src,"Score","2")
        self.assertEqual(d["max_depth"],3)
        self.assertEqual([x["function"] for x in d["failure"]["frames"]],["Score"])

    def test_private(self):
        self.src.write_text('module Ratio\nop F in [secret:Text] read [] edit [] fx [] out I32 give (div 1 0) end')
        d,_=self.cli("run",self.src,"F","private-fixture")
        self.assertNotIn("private-fixture",json.dumps(d))
        self.assertEqual(d["memory"]["live_bytes"],0)

    def test_regression(self):
        p=subprocess.run([sys.executable,ROOT/"tools/regress.py",DEMO/"suite.json",self.src,
                          "--report-version","3"],capture_output=True,timeout=15,
                         env=dict(os.environ,SUNLESS=str(EXE)))
        self.assertEqual(p.returncode,1,p.stderr[:400])
        d=json.loads(p.stdout)
        self.assertEqual(d,json.loads((ROOT/"docs/agent/trace.json").read_text()))
        self.assertEqual([r["result"] for r in d["cases"]],["mismatch","pass"])

    def test_roles(self):
        fixed=self.root/"Guard.sun"
        fixed.write_text(self.src.read_text().replace("module Ratio","module Guard")
                         .replace("(Average count)","(if (eq count 0) 0 (Average count))"))
        d=regress.run(DEMO/"suite.json",fixed,self.src,version=3,show=True)
        row=d["cases"][0]
        self.assertIsNone(row["candidate"]["failure"])
        self.assertEqual(row["baseline"]["failure"]["code"],"SL-R002")
        self.assertEqual(row["baseline"]["diagnostic"]["stdout"]["excerpt"]["expected"],"0\n")

    def test_expected(self):
        demo=ROOT/"examples/compare"
        d=regress.run(demo/"suite.json",demo/"after.sun",demo/"before.sun",version=3)
        self.assertEqual(d["counts"]["pass"],7)
        row=d["cases"][-1]
        for role in ["candidate","baseline"]:
            self.assertIsNone(row[role]["diagnostic"])
            self.assertEqual(row[role]["failure"]["code"],"SL-R001")

    def test_invalid(self):
        for schema in [compare.TRACE.schema,regress.TRACE.schema]:
            jsonschema.Draft202012Validator.check_schema(schema)
        d,_=self.cli("run",self.src,"Score","0")
        d["failure"]["frames"].pop()
        with self.assertRaises(ValueError):
            compare.validate(d,"Score",4,trace=True)
        d["failure"]["frames"].clear()
        with self.assertRaises(jsonschema.ValidationError):
            compare.validate(d,"Score",4,trace=True)

if __name__=="__main__":
    unittest.main()
