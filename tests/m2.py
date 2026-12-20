"""Black-box checks for source, SLB1 verifier and runtime."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

import jsonschema

EXE = os.getenv("SUNLESS", "./sunless")
SCHEMA = json.loads(Path("spec/diagnostics/report.schema.json").read_text())
DEMO = Path("examples/m2.sun")
MOTION = Path("examples/motion.sun")


def call(*args, status=0):
    p = subprocess.run([EXE,*map(str,args)], text=True, capture_output=True, timeout=6)
    if p.returncode != status or "Sanitizer" in p.stderr or "runtime error:" in p.stderr:
        raise AssertionError((args,p.returncode,p.stdout,p.stderr))
    return p


def op(expr, out="I32"):
    return f"op F in [] read [] edit [] fx [] out {out} give {expr} end"


def proc(body, result="0"):
    return f"proc F in [] read [] edit [] fx [] out I32 do {body} give {result} end"


class Runtime(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.source = self.root / "sample.sun"
        self.binary = self.root / "sample.slb"

    def write(self, text):
        self.source.write_text("module Tests\n"+text+"\n")
        return self.source

    def both(self, source, name, *args):
        direct = call("run",source,name,*args).stdout
        target = self.root / "both.slb"
        target.unlink(missing_ok=True)
        call("build",source,target)
        call("verify",target)
        self.assertEqual(call("exec",target,name,*args).stdout,direct)
        return direct.strip()

    def diagnostic(self, source, code):
        d = json.loads(call("check2","--json",self.write(source),status=1).stdout)
        jsonschema.validate(d, SCHEMA)
        self.assertIn(code,[e["code"] for e in d["diagnostics"]])

    def test_01_advance(self):
        self.assertEqual(self.both(MOTION,"Advance",10,4,2),"18")
        self.assertEqual(self.both(MOTION,"Unchanged",10,0,9),"true")

    def test_02_lazy(self):
        for expr, out, value in [
            ("(if false (div 2 0) 7)","I32","7"),
            ("(or true (eq (div 1 0) 0))","Bool","true"),
            ("(and false (eq (div 1 0) 0))","Bool","false")]:
            self.assertEqual(self.both(self.write(op(expr,out)),"F"),value)

    def test_03_swap(self):
        res=json.loads(self.both(DEMO,"Swap",1,2))
        self.assertEqual(res["edit"],dict(x=2,y=1))

    def test_04_failure(self):
        for source in [DEMO]:
            p=call("run",source,"Tick","false",1,1,1,2147483647,status=4)
            self.assertEqual(p.stdout,"")
            self.assertIn("SL-R001",p.stderr)
            self.assertIn("at Tick",p.stderr)

    def test_05_targets(self):
        header="system S in [] read [] edit [a:I32 b:I32] fx [] next "
        self.diagnostic(header+"[a := b] end","SL-S001")
        self.diagnostic(header+"[a := a b := b b := a] end","SL-S002")
        self.diagnostic(header+"[a := a b := b c := 0] end","SL-S003")

    def test_06_for(self):
        for n,r in [(4,6),(0,0),(-1,0)]:
            self.assertEqual(self.both(DEMO,"SumBelow",n),str(r))

    def test_clock_g0(self):
        # Milliseconds, position measured in thousandths of a world unit.
        def step(pause,dt,x,ui):
            return json.loads(self.both(DEMO,"Tick",pause,dt,4,x,ui))["edit"]
        self.assertEqual(step("false",500,10000,2000),dict(x=12000,ui=2500))
        paused=step("true",500,10000,2000)
        self.assertEqual(paused,dict(x=10000,ui=2500))
        self.assertEqual(step("false",250,**paused),dict(x=11000,ui=2750))

    def test_branches(self):
        text=proc("""var i:I32 := 0
            while (lt i 10) do
              when (eq i 5) do return i else set i := (add i 1) end
            end""","-1")
        self.assertEqual(self.both(self.write(text),"F"),"5")
        self.assertEqual(self.both(DEMO,"Factorial",5),"120")

    def test_run_and_scope(self):
        helper="system S in [n:I32] read [y:I32] edit [x:I32] fx [] next [x := (add n y)] end"
        text=proc("var a:I32 := 0 let b:I32 := 3 run u:Unit := (S [2] [b] [a])","a")+" "+helper
        self.assertEqual(self.both(self.write(text),"F"),"5")
        self.diagnostic(text.replace("[b] [a]","[a] [a]"),"SL-M002")
        self.diagnostic(proc("when true do var i:I32 := 0 end","i"),"SL-N001")
        self.diagnostic(proc("let a:I32 := 1 set a := 2"),"SL-S003")
        self.diagnostic(op("(if 1 2 3)"),"SL-T001")
        self.diagnostic(op("(if true 2 false)"),"SL-T001")

    def test_math(self):
        for expr,res in [("(div -7 2)",-3),("(rem -7 2)",-1),("(neg -7)",7),
                         ("(min (max -5 -3) 2)",-3),("(if (not (ge 2 3)) 7 0)",7)]:
            self.assertEqual(self.both(self.write(op(expr)),"F"),str(res))
        for expr in ["(div -2147483648 -1)","(rem -2147483648 -1)","(mul 65536 65536)",
                     "(sub -2147483648 1)","(add 2147483647 1)","(neg -2147483648)"]:
            self.assertIn("SL-R001",call("run",self.write(op(expr)),"F",status=4).stderr)
        self.assertIn("SL-R002",call("run",self.write(op("(div 2 0)")),"F",status=4).stderr)

    def test_limits(self):
        self.assertIn("SL-R003",call("run",self.write(proc("while true do end")),"F",status=4).stderr)
        self.assertIn("SL-R004",call("run",self.write(op("(F)")),"F",status=4).stderr)
        call("run",MOTION,"Advance",1,2,status=2)
        call("run",MOTION,"Advance",1,2,"true",status=2)

    def test_portable_and_deterministic(self):
        call("build",DEMO,self.binary)
        before=self.binary.read_bytes()
        call("build",MOTION,self.binary,status=2)
        self.assertEqual(before,self.binary.read_bytes())
        self.binary.unlink()
        call("build",DEMO,self.binary)
        self.assertEqual(before,self.binary.read_bytes())
        self.assertEqual(before[:4],b"SLB1")

    def test_generated_expressions(self):
        # Independent arithmetic oracle. Bounded leaves avoid overflow.
        import random
        rng=random.Random(741)
        def pair(depth):
            if not depth:
                n=rng.randint(-6,6)
                return str(n),n
            a,x=pair(depth-1)
            b,y=pair(depth-1)
            k=rng.choice(["add","sub","mul","max","min"])
            value={"add":x+y,"sub":x-y,"mul":x*y,"max":max(x,y),"min":min(x,y)}[k]
            return f"({k} {a} {b})",value
        cases=[pair(3) for _ in range(40)]
        body=" ".join(f"when (ne {expr} {value}) do return {i} end"
                      for i,(expr,value) in enumerate(cases,1))
        self.assertEqual(self.both(self.write(proc(body)),"F"),"0")

    def test_nested_calls(self):
        helper="proc Bump in [] read [] edit [n:I32] fx [] out I32 do set n := (add n 1) give n end"
        body=proc("var a:I32 := 1 run b:I32 := (Bump [] [] [a])","(add a b)")
        self.assertEqual(self.both(self.write(body+" "+helper),"F"),"4")
        call_read="op Read in [] read [n:I32] edit [] fx [] out I32 give n end"
        self.assertEqual(self.both(self.write(proc("let x:I32 := 13","(Read x)")+" "+call_read),"F"),"13")
        self.diagnostic(op("(Read 1)")+" "+call_read,"SL-M002")

    def test_context(self):
        import sys
        record=json.loads(call("describe",MOTION,"Unchanged").stdout)
        self.assertEqual(record["calls"],["Advance"])
        call("describe",MOTION,"Absent",status=1)
        cmd=[sys.executable,"tools/context.py",DEMO,"Tick"]
        d=json.loads(subprocess.check_output(cmd))
        self.assertEqual([p["name"] for p in d["params"] if p["mode"]=="edit"],["x","ui"])
        self.assertIn("test_clock_g0",d["contract"]["tests"])
        self.assertNotIn("Factorial",str(d))
        self.assertIn(d["contract"]["rule"],subprocess.check_output(cmd+["--human"],text=True))

    def test_bad_modules(self):
        call("build",self.write(op("(if true 7 8)")),self.binary)
        raw=self.binary.read_bytes()
        for bad in (raw[:10],raw[:-1],raw+b"x",b"!" +raw[1:]):
            self.binary.write_bytes(bad)
            call("verify",self.binary,status=3)
        # Recompute the digest so these mutations reach the structural verifier.
        count=struct.unpack_from("<I",raw,8)[0]
        base=len(raw)-32-16*count
        for offset,value in [(4,0),(8,999999),(base,777),(base+4,2),
                             (base+20,999),(base+32,1),(base+48,5),(base+64,4)]:
            payload=bytearray(raw[:-32])
            struct.pack_into("<i",payload,offset,value)
            self.binary.write_bytes(payload+hashlib.sha256(payload).digest())
            p=call("exec",self.binary,"F",status=3)
            self.assertEqual(p.stdout,"")
            self.assertIn("SL-B001",p.stderr)


if __name__=="__main__":
    unittest.main(verbosity=2)
