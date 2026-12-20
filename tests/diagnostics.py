"""Regression report v2, including byte boundaries and opt-in excerpts."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import jsonschema
ROOT=Path.cwd()
sys.path.insert(0,str(ROOT/"tools"))
import regress
from output_diff import stdout_diff,diagnose

DEMO=ROOT/"examples/compare"
NEW=DEMO/"after.sun"
OLD=DEMO/"before.sun"

def diff(a,b):
    return stdout_diff(a.encode(),b.encode(),True)

class Differences(unittest.TestCase):
    def test_equal(self):
        self.assertIsNone(diff("ő\n","ő\n"))

    def test_multibyte(self):
        d=diff("x\n😀áZ","x\n😀éZ")
        self.assertEqual((d["byte_offset"],d["line"],d["column"]),(7,2,2))
        self.assertEqual(d["excerpt"]["focus"],3)

    def test_empty(self):
        self.assertEqual(diff("","a")["kind"],"longer")
        self.assertEqual(diff("a","")["kind"],"shorter")
        self.assertEqual(diff("","a")["column"],1)

    def test_eof(self):
        d=diff("a\n","a\n\n")
        self.assertEqual((d["byte_offset"],d["line"],d["column"]),(2,2,1))
        self.assertEqual(diff("a\r\n","a\n")["column"],2)

    def test_invalid_utf8(self):
        d=stdout_diff("ő".encode(),b"\xc5",True)
        self.assertEqual((d["byte_offset"],d["column"]),(1,1))
        self.assertEqual(d["excerpt"]["actual"],"\ufffd")

    def test_bounds(self):
        prefix="😀"*4096
        d=diff(prefix+"a"+"ő"*800,prefix+"b"+"x"*20)
        e=d["excerpt"]
        self.assertEqual((len(e["expected"]),len(e["actual"]),e["focus"]),(33,33,16))
        self.assertTrue(e["left_clipped"] and e["actual_clipped"] and e["expected_clipped"])
        self.assertEqual(d["column"],4097)

    def test_no_excerpt(self):
        d=diagnose({"stdout":"secret"},b"private",None)
        self.assertIsNone(d["stdout"]["excerpt"])
        self.assertNotIn("secret",json.dumps(d))
        self.assertNotIn("private",json.dumps(d))

    def test_both(self):
        d=diagnose({"stdout":"expected","trap":"SL-R001"},b"","SL-R002")
        self.assertEqual(d["trap"],dict(expected="SL-R001",actual="SL-R002"))
        self.assertEqual(d["stdout"]["kind"],"shorter")


class Integration(unittest.TestCase):
    def setUp(self):
        t=tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.file=Path(t.name)/"cases.json"
        self.case=dict(id="positive",entry="Score",args=["7"],stdout="29\n")

    def cli(self,*args,code=1):
        self.file.write_text(json.dumps(dict(schema="sunless.regression.v1",cases=[self.case])))
        p=subprocess.run([sys.executable,ROOT/"tools/regress.py",self.file,NEW,*args],
                         env=dict(os.environ,SUNLESS=str(regress.compare.VM)),
                         capture_output=True,timeout=20)
        self.assertEqual(p.returncode,code,p.stderr[:500])
        self.assertNotIn(b"Traceback",p.stderr)
        if code==2:
            self.assertFalse(p.stdout)
            return
        d=json.loads(p.stdout)
        (regress.REPORT if d["schema"].endswith("v2") else regress.LEGACY).validate(d)
        return d["cases"][0]

    def test_default(self):
        row=self.cli("--baseline",OLD)
        self.assertEqual(row["id"],"positive")
        for role in ("candidate","baseline"):
            d=row[role]["diagnostic"]["stdout"]
            self.assertEqual((d["byte_offset"],d["line"],d["column"]),(1,1,2))
            self.assertIsNone(d["excerpt"])
        self.assertFalse(row["metrics"])

    def test_explicit(self):
        e=self.cli("--show-diff")["candidate"]["diagnostic"]["stdout"]["excerpt"]
        self.assertEqual((e["expected"],e["actual"]),("29\n","28\n"))

    def test_unexpected_trap(self):
        self.case.update(args=["2147483647"],stdout="")
        d=self.cli()["candidate"]["diagnostic"]
        self.assertEqual(d["trap"],dict(expected=None,actual="SL-R001"))
        self.assertIsNone(d["stdout"])

    def test_missing_trap(self):
        self.case.update(trap="SL-R001",stdout="28\n")
        d=self.cli()["candidate"]["diagnostic"]
        self.assertEqual(d["trap"],dict(expected="SL-R001",actual=None))

    def test_legacy(self):
        row=self.cli("--report-version","1")
        self.assertNotIn("diagnostic",row["candidate"])
        self.cli("--report-version","1","--show-diff",code=2)

    def test_schema(self):
        jsonschema.Draft202012Validator.check_schema(regress.REPORT.schema)
        d=regress.run(DEMO/"suite.json",NEW,OLD)
        d["cases"][0]["candidate"]["matched"]=False
        with self.assertRaises(jsonschema.ValidationError):
            regress.REPORT.validate(d)

if __name__=="__main__":
    unittest.main()
