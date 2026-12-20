"""Integration and contract checks for the profile comparison tool."""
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
import compare as cmp

BEFORE=ROOT/"examples/compare/before.sun"
AFTER=ROOT/"examples/compare/after.sun"

class Compare(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.other=self.root/"version.sun"

    def cli(self,*args,code=0):
        p=subprocess.run([sys.executable,ROOT/"tools/compare.py",*args],
                         cwd=self.root,capture_output=True,timeout=20,
                         env=dict(os.environ,SUNLESS=str(cmp.VM)))
        self.assertEqual(p.returncode,code,p.stderr[:500])
        self.assertNotIn(b"Traceback",p.stderr)
        self.assertNotIn(b"Sanitizer",p.stderr)
        if code==2:
            self.assertFalse(p.stdout)
            self.assertTrue(p.stderr)
            return
        d=json.loads(p.stdout)
        cmp.REPORT.validate(d)
        return d

    def test_baseline(self):
        d=self.cli(BEFORE,AFTER,"Score","7")
        self.assertEqual(d,json.loads((ROOT/"docs/agent/compare.json").read_text()))
        self.assertEqual(d["result"],"decreased")
        self.assertEqual(d["metrics"]["instructions"],dict(before=14,after=11,delta=-3))
        self.assertEqual(d["functions"][0]["entries"]["delta"],-1)

    def test_gate(self):
        d=self.cli("--fail-on-increase",AFTER,BEFORE,"Score","-7",code=3)
        self.assertEqual(d["increases"],["instructions","calls"])

    def test_unchanged(self):
        d=cmp.compare(BEFORE,BEFORE,"Score",["-3"])
        self.assertEqual(d["result"],"unchanged")
        self.assertEqual(d["functions"],[])

    def test_renamed(self):
        self.other.write_text(BEFORE.read_text().replace("Double","Twice"))
        d=cmp.compare(BEFORE,self.other,"Score",["2"])
        self.assertEqual(d["result"],"redistributed")
        self.assertEqual([(r["name"],r["state"]) for r in d["functions"]],
                         [("Double","absent"),("Twice","entered")])

    def test_changed(self):
        self.other.write_text(AFTER.read_text().replace("(add doubled doubled)","doubled"))
        d=self.cli("--fail-on-increase",BEFORE,self.other,"Score","7",code=1)
        self.assertEqual(d["result"],"behavior_changed")
        self.assertFalse(d["metrics"] or d["functions"])

    def test_trap(self):
        d=self.cli(BEFORE,AFTER,"Score","2147483647",code=4)
        self.assertEqual(d["result"],"trapped")
        self.assertFalse(d["metrics"])

    def test_fixed_error(self):
        self.other.write_text(AFTER.read_text().replace("(Double x)","1"))
        d=cmp.compare(BEFORE,self.other,"Score",["2147483647"])
        self.assertEqual(d["result"],"behavior_changed")
        self.assertEqual((d["before"]["status"],d["after"]["status"]),(4,0))

    def test_slb(self):
        target=self.root/"test.slb"
        subprocess.run([cmp.VM,"build",BEFORE,target],check=True)
        d=cmp.compare(BEFORE,target,"Score",["23"])
        self.assertEqual(d["before"],d["after"])

    def test_resource(self):
        project=ROOT/"examples/resource"
        shutil.copytree(project/"src",self.root/"src")
        src=self.root/"src/App.sun"
        src.write_text(src.read_text().replace("Rows.Balanced ","Rows.Adaptive "))
        fixture=project/"data/grid.slas"
        d=self.cli("--input",fixture,src,project/"src/App.sun","SampleBalanced","input","1","2","0","2")
        self.assertEqual(d["result"],"mixed")
        self.assertEqual(d["input_sha256"],cmp.digest(fixture.read_bytes()))
        self.assertEqual(d["metrics"]["files.direct_bytes"]["delta"],4)
        self.assertLess(d["metrics"]["memory.peak_bytes"]["delta"],0)
        self.assertEqual(d["metrics"]["files.read_at_calls"]["delta"],-1)

    def test_permissions(self):
        src=ROOT/"examples/hello/src/App.sun"
        self.cli(src,src,"Main",code=2)
        d=self.cli("--console",src,src,"Main")
        self.assertEqual(d["result"],"unchanged")

    def test_invalid_module(self):
        bad=self.root/"bad.slb"
        bad.write_bytes(b"invalid")
        self.cli(BEFORE,bad,"Score","7",code=2)

    def test_incomplete(self):
        with self.assertRaises(jsonschema.ValidationError):
            cmp.validate({},"Score",0)

    def test_wrong_totals(self):
        d=json.loads((ROOT/"docs/agent/profile-rows.json").read_text())["cases"][0]["profile"]
        d["calls"]+=1
        with self.assertRaises(ValueError):
            cmp.validate(d,d["entry"],0)

if __name__=="__main__":
    unittest.main()
