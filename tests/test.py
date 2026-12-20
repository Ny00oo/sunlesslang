"""End-to-end conformance tests for the M1 profile."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import jsonschema

sys.path.insert(0, "tools")
from edit import preview

EXE = os.environ.get("SUNLESS", "./sunless")
SCHEMA = json.loads(Path("spec/diagnostics/report.schema.json").read_text())
jsonschema.Draft202012Validator.check_schema(SCHEMA)
VALIDATE = jsonschema.Draft202012Validator(SCHEMA).validate
GOOD = Path("examples/motion.sun").read_bytes()
BAD = Path("tests/negative/argument.sun").read_bytes()


def op(body="x", params="x:I32", name="F", out="I32"):
    return f"op {name} in [{params}] read [] edit [] fx [] out {out} give {body} end"


def check(data, codes=(), ast=True):
    if isinstance(data, str):
        data = data.encode()
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / 'x"y.sun'
        path.write_bytes(data)
        r = subprocess.run([EXE, "check", "--ast" if ast else "--json", path],
                           capture_output=True, timeout=5)
        assert not r.stderr and r.returncode == int(bool(codes)), (r.stderr, r.stdout[:600])
        report = json.loads(r.stdout)
        VALIDATE(report)
        assert report["snapshotId"] == hashlib.sha256(data).hexdigest()
        assert [d["code"] for d in report["diagnostics"]] == list(codes), report
        return report


class Profile(unittest.TestCase):
    def test_01_tree(self):
        first, second = check(GOOD)["operations"]
        self.assertEqual(first["fields"][-1]["let"]["value"], "Advance")
        root = second["give"]
        self.assertEqual(root["value"], "add")
        mul = root["args"][1]
        self.assertEqual(mul["value"], "mul")
        self.assertEqual([x["value"] for x in mul["args"]], ["v","dt"])

    def test_02_argument(self):
        d = check(BAD, ["SL-T001"])["diagnostics"][0]
        self.assertEqual((d["expected"], d["actual"]), ("I32","Bool"))
        for k, expected in [("span", b"true"), ("related", b"I32")]:
            self.assertEqual(BAD[d[k]["start"]:d[k]["end"]], expected)
        check(BAD.replace(b"true",b"v"))

    def test_03_duplicate(self):
        check("module X "+op(params="x:I32 x:I32"), ["SL-N002"])
        check("module X "+op()+ " "+op(), ["SL-N002"])

    def test_04_recover(self):
        source = "module X "+op("(add 1 2")+" "+op(name="Next")
        r = check(source, ["SL-P001"])
        self.assertEqual(r["operations"][0]["name"], "Next")
        check(source.replace("give x end","give absent end"), ["SL-P001","SL-N001"])

    def test_05_unicode(self):
        data = ("\ufeffmodule X # árvíztűrő 🌑\r\n"+op("(add missing 1)")).encode()
        d = check(data, ["SL-N001"])["diagnostics"][0]
        self.assertEqual(d["span"]["start"],data.index(b"missing"))
        self.assertEqual(d["span"]["line"],2)

    def test_06_arity(self):
        check("module X "+op("(add x)"), ["SL-T002"])
        check("module X "+op("(F 1 2)"), ["SL-T002"])

    def test_scope_and_order(self):
        check("module X "+op().replace("give x","let a:I32 := a give x"), ["SL-N001"])
        check("module X "+op("true"), ["SL-T001"])
        check("module X "+op("(eq true false)",out="Bool"))
        check("module X "+op("(eq 1 false)",out="Bool"), ["SL-T001"])
        check("module X "+op("(add a b)"), ["SL-N001","SL-N001"])

    def test_integer(self):
        for x in ("2147483647","-2147483648"):
            check("module X "+op(x))
        for x in ("2147483648","-2147483649","9"*200):
            check("module X "+op(x), ["SL-T001"])

    def test_lex(self):
        for bad in (b"#\xff", b"\x00", b"\r", b"#\xed\xa0\x80", b"@", b"01", b"2x"):
            check(bad,["SL-L001"])
        check("",["SL-P001"])
        check("module X system Tick end",["SL-V001"])
        check("module X "+op("1.2"),["SL-V001"])

    def test_limits(self):
        check("module X "+op("(add 1 "*110+"2"+")"*110), ["SL-V001"])
        check("x "*33000,["SL-V001"])
        check("module X "+op("(add 1 "*95+"2"+")"*95), ast=False)

    def test_edit(self):
        req = json.loads(Path("examples/edit.json").read_text())
        result = preview(GOOD,req)
        self.assertEqual(result, GOOD.replace(b"(mul v dt)",b"(mul (mul v 2) dt)"))
        self.assertEqual(check(GOOD)["operations"][0],check(result)["operations"][0])
        for data, patch in [(result,req),(GOOD,dict(req,expectedHash="0"*64))]:
            with self.assertRaisesRegex(ValueError,"SL-E001"):
                preview(data,patch)
        for text in ("true", "v dt", "v #"):
            with self.assertRaises(ValueError):
                preview(GOOD,dict(req,replacement=text))

    def test_modes(self):
        file = "tests/negative/argument.sun"
        cmd = [EXE,"check","--json",file]
        a = subprocess.run(cmd,capture_output=True)
        self.assertEqual(a.stdout,subprocess.run(cmd,capture_output=True).stdout)
        VALIDATE(json.loads(a.stdout))
        r = subprocess.run([EXE,"check",file],capture_output=True)
        self.assertIn(b":7:32 SL-T001",r.stderr)
        self.assertIn(b"M1",subprocess.check_output([EXE,"--version"]))
        self.assertEqual(subprocess.run([EXE,"check"],capture_output=True).returncode,2)


if __name__ == "__main__":
    unittest.main(verbosity=2)
