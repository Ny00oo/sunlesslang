"""Generic contracts, specialization identity and source/SLB parity."""
import json
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

import jsonschema

EXE = Path(os.getenv("SUNLESS","./sunless")).resolve()
DEMO = Path("examples/generic").resolve()
APP = DEMO/"src/App.sun"
LIB = (DEMO/"src/Utility.sun").read_text()
IDENTITY = "pub op Id types [T] in [x:T] read [] edit [] fx [] out T give (take x) end\n"


def op(body, out="I32", params="", name="Test"):
    return f"pub op {name} in [{params}] read [] edit [] fx [] out {out} give {body} end\n"


class Generics(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.src=self.root/"Demo.sun"
        (self.root/"Utility.sun").write_text(LIB)

    def cli(self,*args,rc=0,cwd=None):
        p=subprocess.run([EXE,*args],cwd=cwd or self.root,timeout=8,capture_output=True,
                         env=dict(os.environ,SUNLESS_AUDIT="1"))
        self.assertEqual(p.returncode,rc,(args,p.stdout[:400],p.stderr[:500]))
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        if b"allocations=" in p.stderr:
            self.assertIn(b"live_bytes=0",p.stderr)
        return p.stdout

    def write(self,body):
        self.src.write_text("module Demo\n"+body)

    def check_error(self,body,code):
        self.write(body)
        d=json.loads(self.cli("check4","--json",self.src,rc=1))
        jsonschema.validate(d,json.loads(Path("spec/diagnostics/report.schema.json").read_text()))
        self.assertIn(code,[e["code"] for e in d["diagnostics"]],d)
        return next(e for e in d["diagnostics"] if e["code"]==code)

    def execute(self,body,expected,*args):
        self.write(body)
        a=self.cli("run",self.src,"Test",*args)
        self.assertEqual(json.loads(a),expected)
        self.cli("build",self.src,"test.slb")
        self.cli("verify","test.slb")
        self.src.unlink()
        self.assertEqual(a,self.cli("exec","test.slb","Test",*args))

    def test_project(self):
        self.cli("run",cwd=DEMO)
        self.assertEqual(self.cli("run",APP,"Score","7"),b"42\n")
        self.assertEqual(json.loads(self.cli("run",APP,"Move","1,2","8,9","true")),dict(x=8,y=9))
        graph=json.loads(self.cli("graph",APP))
        jsonschema.validate(graph,json.loads(Path("spec/api/graph.schema.json").read_text()))
        self.assertEqual(graph,json.loads(self.cli("graph",APP)))
        self.assertEqual(set(graph["specializations"]),{"Utility.Choose<Point>","Utility.Twice<I32>",
            "Utility.Twice<F32>","Utility.FourTimes<I32>"})
        self.cli("build",APP,"a.slb")
        self.cli("build",APP,"b.slb")
        raw=(self.root/"a.slb").read_bytes()
        self.assertEqual(raw,(self.root/"b.slb").read_bytes())
        self.assertEqual(struct.unpack_from("<I",raw,4)[0],7)
        self.assertEqual(raw.count(b"Utility.Twice<I32>"),1)
        self.assertEqual(self.cli("exec","a.slb","Score","7"),b"42\n")

    def test_context(self):
        for name in ["Utility.Twice","Utility.FourTimes","Utility.FourTimes<I32>"]:
            record=json.loads(self.cli("describe",APP,name))
            record["contract"]=json.loads(Path("spec/api/rules.json").read_text())["op"]
            jsonschema.validate(record,json.loads(Path("spec/api/index.schema.json").read_text()))
            if name=="Utility.Twice":
                self.assertIn("Number",record["typeParameters"][0]["requires"])
                self.assertEqual(record["instances"],["Utility.Twice<I32>","Utility.Twice<F32>"])
            elif name=="Utility.FourTimes":
                self.assertEqual(record["calls"],["Utility.Twice<T>"])
            else:
                self.assertEqual(record["typeArguments"],["I32"])
                self.assertEqual(record["calls"],["Utility.Twice<I32>"])

    def test_arity(self):
        for expr,got in [("(Id 7)","0"),("(Id<I32,Bool> 7)","2")]:
            e=self.check_error(IDENTITY+op(expr),"SL-G001")
            self.assertEqual((e["expected"],e["actual"]),("1",got))
        self.check_error(op("2",name="F")+op("(F<I32>)"),"SL-G001")

    def test_copy(self):
        d=self.check_error('use Utility as U\n'+op('(U.Choose<Text> true "a" "b")',"Text"),"SL-G002")
        self.assertEqual(d["expected"],"Copy")
        self.assertEqual(d["related"]["source"],"Utility.sun")
        self.check_error('use Utility as U\npub record P [s:Text] end\n'+
                         op("(U.Choose<P> true a b)","P","a:P b:P"),"SL-G002")

    def test_unused_contract(self):
        self.check_error(IDENTITY.replace("(take x)","(add x x)"),"SL-G003")
        self.check_error(IDENTITY.replace("(take x)","x"),"SL-M003")
        self.check_error(IDENTITY.replace("(take x)","(Unknown x)"),"SL-N001")

    def test_template_only(self):
        self.write(IDENTITY)
        self.cli("check4",self.src)
        info=json.loads(self.cli("describe",self.src,"Id"))
        self.assertEqual(info["instances"],[])
        self.cli("build",self.src,"unused.slb",rc=1)
        self.assertFalse((self.root/"unused.slb").exists())

    def test_constraints(self):
        for wrong in ("T T","T requires [Copy Copy]","T requires [Bogus]","T requires []"):
            self.check_error(IDENTITY.replace("types [T]",f"types [{wrong}]"),"SL-G003")
        self.check_error("use Utility as U\n"+op("(U.Twice<Bool> true)","Bool"),"SL-G002")

    def test_integer(self):
        rem="op Mod types [T requires [Integer]] in [a:T b:T] read [] edit [] fx [] out T give (rem a b) end\n"
        self.check_error(rem+op("(Mod<F64> 5.0 2.0)","F64"),"SL-G002")
        self.execute(rem+op("(Mod<U64> 14 5)","U64"),4)

    def test_equatable(self):
        eq="op Same types [A requires [Equatable]] in [] read [x:A y:A] edit [] fx [] out Bool give (eq x y) end\n"
        self.check_error(eq.replace(" requires [Equatable]",""),"SL-G003")
        self.execute(eq+op("(Same<Text> a b)","Bool","a:Text b:Text"),True,"é","é")

    def test_take(self):
        self.execute(IDENTITY+op("(Id<Text> (take s))","Text","s:Text"),"alma","alma")

    def test_nested(self):
        wrap="op Wrap types [T] in [x:T] read [] edit [] fx [] out Option<T> give (tag Option<T> Some (take x)) end\n"
        self.execute(IDENTITY+wrap+op('(Id<Option<Text>> (Wrap<Text> "ok"))',"Option<Text>"),
                     {"tag":"Some","values":["ok"]})

    def test_multiple(self):
        first="op First types [T requires [Copy] U] in [x:T y:U] read [] edit [] fx [] out T give x end\n"
        self.execute(first+op('(First<I32,Text> 42 "str")'),42)

    def test_static_forwarding(self):
        bad="use Utility as U\nop F types [T requires [Copy]] in [x:T] read [] edit [] fx [] out T give (U.Twice<T> x) end"
        self.check_error(bad,"SL-G002")

    def test_private(self):
        (self.root/"Private.sun").write_text("module Private\n"+IDENTITY[4:])
        self.check_error("use Private as P\n"+op("(P.Id<I32> 2)"),"SL-I006")

    def test_alias_dedup(self):
        self.execute("use Utility as A use Utility as B\n"+op("(add (A.Twice<I32> 3) (B.Twice<I32> 4))"),14)
        self.assertEqual((self.root/"test.slb").read_bytes().count(b"Utility.Twice<I32>"),1)

    def test_nominal(self):
        for mod in ["Left","Right"]:
            (self.root/(mod+".sun")).write_text(f"module {mod}\npub record P [x:I32] end")
        self.execute("use Left as A use Right as B\n"+IDENTITY+
                     op("(add (get (Id<A.P> a) x) (get (Id<B.P> b) x))","I32","a:A.P b:B.P"),9,"4","5")
        raw=(self.root/"test.slb").read_bytes()
        self.assertIn(b"Id<Left.P>",raw)
        self.assertIn(b"Id<Right.P>",raw)

    def test_recursion(self):
        loop="op Loop types [T requires [Copy]] in [x:T n:I32] read [] edit [] fx [] out T give (if (eq n 0) x (Loop<T> x (sub n 1))) end\n"
        self.execute(loop+op("(Loop<I32> 17 10)"),17)

    def test_type_mismatch(self):
        self.check_error(IDENTITY+op("(Id<I32> true)"),"SL-T001")
        self.check_error(IDENTITY+IDENTITY,"SL-N002")

    def test_invalid_instantiation(self):
        self.check_error(IDENTITY+op("(Id<> 1)"),"SL-G001")
        self.check_error(IDENTITY.replace("op Id","proc Id"),"SL-G003")
        self.check_error(IDENTITY.replace("types [T]","types [T A B C D E F G H]"),"SL-V001")

    def test_growth(self):
        grow="op Grow types [T] in [] read [] edit [] fx [] out I32 give (Grow<Option<T>>) end\n"
        self.check_error(grow+op("(Grow<I32>)"),"SL-V001")

    def test_forward_nested(self):
        f="op TwiceWrap types [U] in [y:U] read [] edit [] fx [] out Option<U> give (Id<Option<U>> (tag Option<U> Some (take y))) end\n"
        self.execute(f+IDENTITY+op("(TwiceWrap<I32> 23)","Option<I32>"),{"tag":"Some","values":[23]})

    def test_invalid_symbol(self):
        self.cli("build",APP,"m.slb")
        raw=(self.root/"m.slb").read_bytes()
        body=raw[:-32].replace(b"Twice<I32>",b"Twice<I32,",1)
        self.assertNotEqual(body,raw[:-32])
        (self.root/"bad.slb").write_bytes(body+hashlib.sha256(body).digest())
        self.cli("verify","bad.slb",rc=3)

    def test_overflow(self):
        self.write("use Utility as U\n"+op("(U.Twice<I32> 2147483647)"))
        self.cli("run",self.src,"Test",rc=4)
        self.cli("build",self.src,"x.slb")
        self.cli("exec","x.slb","Test",rc=4)


if __name__=="__main__":
    unittest.main()
