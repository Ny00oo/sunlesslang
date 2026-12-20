"""Contract, accounting and CLI checks for multi-case regression runs."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import jsonschema
ROOT=Path.cwd()
sys.path.insert(0,str(ROOT/"tools"))
import regress as reg
DEMO=ROOT/"examples/compare"
NEW=DEMO/"after.sun"
OLD=DEMO/"before.sun"
RES=ROOT/"examples/resource"

class Regression(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.file=self.root/"suite.json"
        self.case=dict(id="test",entry="Score",args=["7"],stdout="28\n")
        self.suite=dict(schema="sunless.regression.v1",cases=[self.case])

    def save(self):
        self.file.write_text(json.dumps(self.suite))
        return self.file

    def cli(self,*args,code=0):
        p=subprocess.run([sys.executable,ROOT/"tools/regress.py",*args],
            cwd=self.root,env=dict(os.environ,SUNLESS=str(reg.compare.VM)),
            capture_output=True,timeout=25)
        self.assertEqual(p.returncode,code,p.stderr[:500])
        self.assertNotIn(b"Traceback",p.stderr)
        if not p.stdout:
            self.assertEqual(code,2)
            self.assertTrue(p.stderr)
            return
        d=json.loads(p.stdout)
        reg.REPORT.validate(d)
        self.assertEqual(sum(d["counts"].values()),len(d["cases"]))
        return d

    def test_score(self):
        d=self.cli(DEMO/"suite.json",NEW,"--baseline",OLD)
        self.assertEqual(d,json.loads((ROOT/"docs/agent/regress-score.json").read_text()))
        self.assertEqual(d["counts"]["pass"],7)

    def test_resource(self):
        d=self.cli(RES/"suite.json",RES/"src/App.sun","--input",RES/"data/grid.slas")
        self.assertEqual(d,json.loads((ROOT/"docs/agent/regress-resource.json").read_text()))
        self.assertEqual(d["counts"]["pass"],3)

    def test_prepare_once(self):
        with patch.object(reg.compare,"prepare",wraps=reg.compare.prepare) as prepare:
            reg.run(DEMO/"suite.json",NEW,OLD)
            self.assertEqual(prepare.call_count,2)

    def test_same_wrong(self):
        self.case.update(stdout="29\n",limits={"calls":{"max":0}})
        d=self.cli(self.save(),NEW,"--baseline",NEW,code=1)
        row=d["cases"][0]
        self.assertFalse(row["baseline"]["matched"] or row["candidate"]["matched"])
        self.assertEqual(row["metrics"],{})

    def test_limits(self):
        self.case["limits"]={"instructions":{"max":13,"max_delta":2}}
        d=self.cli(self.save(),OLD,"--baseline",NEW,code=3)
        self.assertEqual([x["actual"] for x in d["cases"][0]["violations"]],[14,3])

    def test_override(self):
        self.suite["limits"]={"instructions":{"max":10,"max_delta":-3}}
        self.case["limits"]={"instructions":{"max":11}}
        d=reg.run(self.save(),NEW,OLD)
        self.assertEqual(d["counts"]["pass"],1)
        self.suite["limits"]["instructions"]["max_delta"]=-4
        d=reg.run(self.save(),NEW,OLD)
        self.assertEqual(d["counts"]["limit"],1)

    def test_continue(self):
        self.suite["cases"] += [dict(self.case,id="bad",stdout="28"),
            dict(self.case,id="cost",limits={"calls":{"max":0}}),
            dict(self.case,id="unknown",entry="Missing"),dict(self.case,id="last")]
        d=self.cli(self.save(),NEW,code=2)
        self.assertEqual(d["counts"],dict(error=1,mismatch=1,limit=1,**{"pass":2}))
        self.assertEqual(d["cases"][-1]["result"],"pass")

    def test_expected_trap(self):
        self.case.update(trap="SL-R002",stdout="",args=["2147483647"])
        self.assertEqual(reg.run(self.save(),NEW)["counts"]["mismatch"],1)
        self.case.update(trap="SL-R001",args=["0"])
        self.assertEqual(reg.run(self.save(),NEW)["counts"]["mismatch"],1)

    def test_requires_baseline(self):
        self.assertIsNone(self.cli(DEMO/"suite.json",NEW,code=2))

    def test_invalid(self):
        for bad in [dict(limits={"typo":{"max":1}}),dict(cases=[]),
                    dict(console=True),dict(cases=[self.case,self.case]),
                    dict(cases=[dict(self.case,args=["\0"])])]:
            with self.assertRaises((ValueError,jsonschema.ValidationError)):
                reg.load(json.dumps(dict(self.suite,**bad)),None)

    def test_duplicate_keys(self):
        with self.assertRaises(ValueError):
            reg.load('{"cases":[],"cases":[]}',None)

    def test_denied(self):
        d=self.cli(RES/"suite.json",RES/"src/App.sun",code=2)
        self.assertEqual(d["counts"]["error"],3)

    def test_binary(self):
        module=self.root/"test.slb"
        reg.compare.prepare(NEW,module)
        self.assertEqual(reg.run(self.save(),module),reg.run(self.file,NEW))

    def test_console(self):
        src=ROOT/"examples/hello/src/App.sun"
        self.case.update(entry="Main",args=[],stdout="Sunless Engine\n0\n")
        self.assertEqual(reg.run(self.save(),src)["counts"]["error"],1)
        self.assertEqual(reg.run(self.file,src,console=True)["counts"]["pass"],1)

if __name__=="__main__":
    unittest.main()
