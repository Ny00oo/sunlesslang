"""Conformance and lifetime probes for the M3 source profile."""
from pathlib import Path
import json
import os
import re
import subprocess
import sys
import tempfile
import unittest

import jsonschema

EXE = os.environ.get("SUNLESS","./sunless")
DEMO = "examples/m3.sun"
schema = json.loads(Path("spec/diagnostics/report.schema.json").read_text())


def op(out, expr, params="", bindings=""):
    return f"op Test in [{params}] read [] edit [] fx [] out {out} {bindings} give {expr} end"


def proc(out, body, expr):
    return f"proc Test in [] read [] edit [] fx [] out {out} do {body} give {expr} end"


class Data(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = Path(folder.name)/"test.sun"

    def source(self, text):
        self.path.write_text("module Tests\n"+text+"\n")
        return self.path

    def cli(self, *args, status=0):
        result = subprocess.run([EXE,*map(str,args)], text=True, capture_output=True,
                                env=dict(os.environ,SUNLESS_AUDIT="1"),timeout=6)
        self.assertEqual(result.returncode,status,(result.stdout,result.stderr,args))
        self.assertNotIn("Sanitizer",result.stderr)
        self.assertNotIn("runtime error:",result.stderr)
        return result

    def reject(self,text,code):
        d=json.loads(self.cli("check3","--json",self.source(text),status=1).stdout)
        jsonschema.validate(d,schema)
        self.assertEqual(d["profile"],"M3")
        self.assertIn(code,[e["code"] for e in d["diagnostics"]],d)
        return d["diagnostics"]

    def evaluate(self,path,name,*args,trap=None):
        p=self.cli("run",path,name,*args,status=4 if trap else 0)
        # Recheck every execution in a fresh process from the saved bytes.
        with tempfile.TemporaryDirectory() as output:
            target=Path(output)/"test.slb"
            self.cli("build",path,target)
            saved=self.cli("exec",target,name,*args,status=4 if trap else 0)
            self.assertEqual((p.stdout,p.stderr),(saved.stdout,saved.stderr))
        m=re.search(r"allocations=(\d+) releases=(\d+) live_bytes=(\d+)",p.stderr)
        self.assertIsNotNone(m,p.stderr)
        self.assertEqual(m[1],m[2])
        self.assertEqual(m[3],"0")
        self.allocations=int(m[1])
        if trap:
            self.assertIn(trap,p.stderr)
            self.assertEqual(p.stdout,"")
            return
        return json.loads(p.stdout)

    def test_01_move(self):
        d=self.reject(op("Text","(take s)","s:Text","let b:Text := (take s)"),"SL-M001")
        self.assertIn("related",d[0])
        self.reject(op("Text","s","s:Text"),"SL-M003")
        self.assertEqual(self.evaluate(DEMO,"Transfer","fény"),5)
        self.assertEqual(self.allocations,1)

    def test_02_borrow(self):
        self.reject("op Test in [] read [s:Text] edit [] fx [] out Text give (take s) end","SL-M002")
        p="proc Helper in [] read [x:Text] edit [y:Text] fx [] out Unit do give unit end "
        self.reject(p+proc("I32",'var a:Text := "x" run u:Unit := (Helper [] [a] [a])',"0"),"SL-M002")

    def test_03_exhaustive(self):
        self.reject(op("I32","(match r [Ok [x] x])","r:Result<I32,I32>"),"SL-T003")
        self.reject(op("I32","0","","let r:Result<I32,Bool> := (tag Result<I32,Bool> Ok 1)"),"SL-T004")

    def test_integrate(self):
        r=self.evaluate(DEMO,"Integrate",0.5,"4,-2,6","10,20,30")
        self.assertEqual(r,dict(result=None,edit=dict(p=dict(x=12,y=19,z=33))))
        self.assertEqual(self.allocations,3)
        self.cli("run",DEMO,"Integrate",1,"1,2","3,4,5",status=2)

    def test_reals(self):
        self.assertEqual(self.evaluate(DEMO,"Precision",1,2),1.25)
        for t,expected in [("F32",16777216),("F64",16777217)]:
            p=self.source(op(t,"(add 16777216.0 1.0)"))
            self.assertEqual(self.evaluate(p,"Test"),expected)
        self.reject(op("F32","(mul x y)","x:F32 y:F64"),"SL-T001")
        self.assertEqual(self.evaluate(self.source(op("F32","(div 1.0 0.0)")),"Test"),"Infinity")

    def test_integer_width(self):
        top=2**64-1
        self.assertEqual(self.evaluate(self.source(op("U64","(add a 0)","a:U64")),"Test",top),top)
        self.evaluate(self.source(op("U64","(add a 1)","a:U64")),"Test",top,trap="SL-R001")
        self.reject(op("U64",str(top+1)),"SL-T001")
        self.reject(op("I32","2147483648"),"SL-T001")

    def test_record_errors(self):
        decl="record A [v:F32] end record B [v:F32] end "
        for expr in ["(make A [])","(make A [v := 2.0 v := 1.0])","(make B [v := 1.0])"]:
            self.reject(decl+op("A",expr),"SL-T001")
        self.reject(decl+op("F32","(get a wrong)","a:A"),"SL-T001")

    def test_with_nested(self):
        decl="record A [x:I32 y:I32] end record B [a:A] end "
        text=op("B","(make B [a := (with a [y := 10])])","","let a:A := (make A [y := 1 x := 2])")
        self.assertEqual(self.evaluate(self.source(decl+text),"Test"),{"a":{"x":2,"y":10}})

    def test_tag_match(self):
        for arg,n,d in [("true",42,2.5),("false",-1,-1)]:
            self.assertEqual(self.evaluate(DEMO,"Distance",arg),d)
            self.assertEqual(self.evaluate(DEMO,"Default",arg),n)
        expr='(match (tag Option<Text> Some "ok") [Some [s] (take s)] [None [] "missing"])'
        self.assertEqual(self.evaluate(self.source(op("Text",expr)),"Test"),"ok")

    def test_try(self):
        for arg,k,x in [("true","Ok",42),("false","Err","hiányzó adat")]:
            self.assertEqual(self.evaluate(DEMO,"Checked",arg),dict(tag=k,values=[x]))
            self.assertGreater(self.allocations,0)
        p='proc Fail in [] read [] edit [] fx [] out Result<I32,Text> do give (tag Result<I32,Text> Err "bad") end '
        self.reject(p+proc("I32","try r:I32 := (Fail [] [] [])","r"),"SL-T001")
        self.assertEqual(self.evaluate(self.source(p+proc("Result<Bool,Text>","try r:I32 := (Fail [] [] [])","(tag Result<Bool,Text> Ok true)")),"Test"),{"tag":"Err","values":["bad"]})

    def test_early_return_and_trap(self):
        body='let a:Text := "old" when true do let b:Text := "new" return (take b) end'
        self.assertEqual(self.evaluate(self.source(proc("Text",body,"(take a)")),"Test"),"new")
        self.assertEqual(self.allocations,2)
        self.evaluate(self.source(proc("I32",'let a:Text := "abc"',"(div 1 0)")),"Test",trap="SL-R002")
        self.assertEqual(self.allocations,1)

    def test_loop_lifetime(self):
        text=proc("Text",'var s:Text := "a" for i from 0 until 500 do let tmp:Text := (take s) set s := "b" end',"(take s)")
        self.assertEqual(self.evaluate(self.source(text),"Test"),"b")
        self.assertEqual(self.allocations,501)
        self.reject(proc("I32",'let s:Text := "a" for i from 0 until 3 do let t:Text := (take s) end',"0"),"SL-M001")

    def test_text(self):
        self.assertEqual(self.evaluate(self.source(op("Text",r'"a\n\"#ő"')),"Test"),'a\n"#ő')
        self.reject(op("Text",r'"\q"'),"SL-L001")
        self.reject(op("Text",'"unterminated'),"SL-L001")

    def test_discard_and_nested_result(self):
        self.reject(op("I32","(match r [Ok [_] 0] [Err [_] 0])","r:Result<I32,I32>"),"SL-T004")
        nested="(match (tag Option<Result<I32,Bool>> Some (tag Result<I32,Bool> Ok 16)) [None [] 0] [Some [r] (match r [Ok [n] n] [Err [b] -1])])"
        self.assertEqual(self.evaluate(self.source(op("I32",nested)),"Test"),16)

    def test_mixed_lifetime(self):
        text = 'record Message [id:I32 body:Text] end '
        text += op("I32","(get m id)","s:Text","let m:Message := (make Message [body := (take s) id := 7])")
        self.assertEqual(self.evaluate(self.source(text),"Test","hello"),7)
        self.assertEqual(self.allocations,2)
        self.cli("run",DEMO,"Transfer",os.fsdecode(b"\xff"),status=2)

    def test_move_merge(self):
        self.reject(proc("Text",'let a:Text := "a" when true do let s:Text := (take a) end',"(take a)"),"SL-M001")
        path=self.source(proc("Text",'let a:Text := "a" when true do return (take a) end',"(take a)"))
        self.assertEqual(self.evaluate(path,"Test"),"a")

    def test_context(self):
        d=json.loads(subprocess.check_output([sys.executable,"tools/context.py",DEMO,"Integrate"]))
        self.assertEqual(d["profile"],"M3")
        self.assertEqual(d["params"][-1]["type"],"Position")
        self.assertEqual(set(d["layouts"]), {"Position","Velocity"})
        self.assertEqual(d["layouts"]["Velocity"]["arms"][0]["fields"][2],dict(name="z",type="F32"))

    def test_compat(self):
        self.cli("check2",DEMO,status=1)
        target=self.path.with_suffix(".slb")
        self.cli("build",DEMO,target)
        self.assertEqual(self.cli("verify",target).stdout,"OK SLB2\n")
        self.assertEqual(self.cli("exec",target,"Default","true").stdout,"42\n")
        self.assertEqual(self.cli("exec","examples/m2.slb","Factorial",5).stdout,"120\n")


if __name__=="__main__":
    unittest.main(verbosity=2)
