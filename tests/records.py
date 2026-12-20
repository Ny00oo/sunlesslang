"""M4.7 nominal generic records, layout, ownership and persisted code."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

import jsonschema
from slb2 import Layout

EXE=Path(os.environ.get("SUNLESS","./sunless")).resolve()
DEMO=Path("examples/records").resolve()
APP=DEMO/"src/App.sun"
BOX="pub record Box types [T] [item:T] end\n"
VECTOR="pub record Vector3 types [T requires [Number]] [x:T y:T z:T] end\n"


def op(out,expr,params="",bindings=""):
    return f"pub op Test in [{params}] read [] edit [] fx [] out {out} {bindings} give {expr} end\n"


class DataCase(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name).resolve()
        self.src=self.root/"Demo.sun"

    def cli(self,*args,rc=0,cwd=None):
        p=subprocess.run([EXE,*args],cwd=cwd or self.root,env=dict(os.environ,SUNLESS_AUDIT="1"),
                         capture_output=True,timeout=8)
        self.assertEqual(p.returncode,rc,(args,p.stdout[:400],p.stderr[:500]))
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        if b"allocations=" in p.stderr:
            self.assertIn(b"live_bytes=0",p.stderr)
        return p.stdout

    def write(self,body):
        self.src.write_text("module Demo\n"+body)

    def reject(self,body,code):
        self.write(body)
        d=json.loads(self.cli("check4","--json",self.src,rc=1))
        jsonschema.validate(d,json.loads(Path("spec/diagnostics/report.schema.json").read_text()))
        self.assertIn(code,[e["code"] for e in d["diagnostics"]],d)
        return next(e for e in d["diagnostics"] if e["code"]==code)

    def evaluate(self,body,expected,*args):
        self.write(body)
        direct=self.cli("run",self.src,"Test",*args)
        self.assertEqual(json.loads(direct),expected)
        self.cli("build",self.src,"test.slb")
        self.cli("verify","test.slb")
        self.src.unlink()
        self.assertEqual(self.cli("exec","test.slb","Test",*args),direct)

class Records(DataCase):
    def test_project(self):
        self.cli("run",cwd=DEMO)
        self.cli("build",APP,"a.slb")
        self.cli("build",APP,"b.slb")
        self.assertEqual((self.root/"a.slb").read_bytes(),(self.root/"b.slb").read_bytes())
        for name,params,expected in [
            ("Translate",["1.5,2,-1","2.5,-4,0.5"],dict(x=4,y=-2,z=-0.5)),
            ("Grid",["1,2,3","4,5,6"],dict(x=5,y=7,z=9)),
            ("Labels",["nap","hold"],dict(left="nap",right="hold")),
            ("Endpoints",["1,2,3","4,5,6"],dict(left=dict(x=1,y=2,z=3),right=dict(x=4,y=5,z=6)))]:
            direct=self.cli("run",APP,name,*params)
            self.assertEqual(json.loads(direct),expected)
            self.assertEqual(self.cli("exec","a.slb",name,*params),direct)

    def test_graph(self):
        d=json.loads(self.cli("graph",APP))
        jsonschema.validate(d,json.loads(Path("spec/api/graph.schema.json").read_text()))
        pair,vector=d["recordTemplates"]
        self.assertEqual(pair["name"],"Pair")
        self.assertEqual({i["name"]:i["copy"] for i in pair["instances"]},
                         {"Geometry.Pair<Geometry.Vector3<I32>>":True,"Geometry.Pair<Text>":False})
        self.assertEqual(len(vector["instances"]),2)
        self.assertIn("Number",vector["typeParameters"][0]["requires"])

    def test_context(self):
        d=json.loads(self.cli("describe",APP,"Endpoints"))
        d["contract"]=json.loads(Path("spec/api/rules.json").read_text())["op"]
        jsonschema.validate(d,json.loads(Path("spec/api/index.schema.json").read_text()))
        self.assertEqual(d["layouts"][d["out"]]["typeArguments"],["Geometry.Vector3<I32>"])
        xyz=d["layouts"]["Geometry.Vector3<I32>"]["arms"][0]["fields"]
        self.assertEqual([x["type"] for x in xyz],["I32"]*3)

    def test_substitution(self):
        self.evaluate(BOX+"pub record Envelope types [U] [inner:Box<Option<U>>] end\n"+
            op("Envelope<Text>",'(make Envelope<Text> [inner := (make Box<Option<Text>> [item := (tag Option<Text> Some "é")])])'),
            {"inner":{"item":{"tag":"Some","values":["é"]}}})

    def test_order(self):
        self.evaluate("pub record Map types [K V] [key:K data:V] end\n"+
            op("Map<I32,Text>",'(make Map<I32,Text> [data := "text" key := 12])'),
            {"key":12,"data":"text"})

    def test_forwarded_op(self):
        self.evaluate(BOX+
            "pub op Unbox types [U requires [Copy]] in [b:Box<U>] read [] edit [] fx [] out U give (get b item) end\n"+
            "pub op Through types [T requires [Copy]] in [b:Box<T>] read [] edit [] fx [] out T give (Unbox<T> b) end\n"+
            op("I32","(Through<I32> (make Box<I32> [item := 44]))"),44)

    def test_make_with(self):
        self.evaluate(BOX+op("Box<I32>","(with a [item := 12])","a:Box<I32>"),dict(item=12),"7")

    def test_move(self):
        self.evaluate(BOX+op("Box<Text>","(take b)","","let b:Box<Text> := (make Box<Text> [item := \"abc\"])"),
                      dict(item="abc"))

    def test_copy_from_fields(self):
        self.evaluate("pub record Token types [T] [id:I32] end\n"+
                      op("Token<Text>","x","x:Token<Text>"),dict(id=8),"8")

    def test_ownership(self):
        self.reject(BOX+op("Box<Text>","x","x:Box<Text>"),"SL-M003")
        self.reject(BOX+op("Box<Text>","(take x)","x:Box<Text>","let y:Box<Text> := (take x)"),"SL-M001")
        self.reject(BOX+op("Text","(get x item)","x:Box<Text>"),"SL-T001")

    def test_copy_constraint(self):
        body=BOX+"pub op Clone types [T requires [Copy]] in [x:T] read [] edit [] fx [] out T give x end\n"
        self.reject(body+op("Box<Text>","(Clone<Box<Text>> x)","x:Box<Text>"),"SL-G002")
        self.evaluate(body+op("Box<I32>","(Clone<Box<I32>> x)","x:Box<I32>"),dict(item=2),"2")

    def test_arity(self):
        for name in ["Box","Box<>","Box<I32,Bool>"]:
            self.reject(BOX+op("I32","0","x:"+name),"SL-G001")
        self.reject("record Fixed [x:I32] end\n"+op("I32","0","x:Fixed<I32>"),"SL-G001")

    def test_constraints(self):
        d=self.reject(VECTOR+op("I32","0","v:Vector3<Text>"),"SL-G002")
        self.assertEqual((d["expected"],d["actual"]),("Number","Text"))
        self.reject(VECTOR+"pub record Cell types [T] [v:Vector3<T>] end","SL-G002")
        self.reject(BOX.replace("[T]","[T T]"),"SL-G003")

    def test_fields(self):
        for expr in ["(make Box<I32> [])","(make Box<I32> [item := true])",
                     "(make Box<I32> [item := 1 item := 2])","(make Box<I32> [x := 1])"]:
            self.reject(BOX+op("Box<I32>",expr),"SL-T001")
        self.reject(BOX.replace("item:T","item:T item:T"),"SL-N002")

    def test_recursive(self):
        for typ in ["Box<T>","Option<Box<T>>"]:
            d=self.reject(BOX.replace("item:T","item:"+typ),"SL-G004")
            self.assertEqual(d["related"]["line"],2)
        self.reject("record A types [T] [b:B<T>] end record B types [T] [a:A<T>] end","SL-V001")

    def test_limits(self):
        self.reject("pub record P types [T] [x:T] end\n"+op("I32","0","a:"+"P<"*17+"I32"+">"*17),"SL-V001")
        self.reject(BOX+BOX,"SL-N002")
        self.reject(BOX+"record Box [item:I32] end","SL-N002")

    def test_private(self):
        (self.root/"Lib.sun").write_text("module Lib\n"+BOX[4:])
        self.reject("use Lib as L\n"+op("I32","0","x:L.Box<I32>"),"SL-I006")
        self.reject(BOX+"record Hidden [i:I32] end\n"+op("I32","0","x:Box<Hidden>"),"SL-I009")
        self.reject("record H [i:I32] end\npub record P types [T] [s:H x:T] end","SL-I009")

    def test_nominal(self):
        for name in ["A","B"]:
            (self.root/(name+".sun")).write_text("module "+name+"\n"+BOX)
        self.reject("use A as X use B as Y\n"+op("Y.Box<I32>","a","a:X.Box<I32>"),"SL-T001")
        self.reject(BOX+op("Box<Bool>","a","a:Box<I32>"),"SL-T001")

    def test_alias(self):
        (self.root/"Lib.sun").write_text("module Lib\n"+BOX)
        self.evaluate("use Lib as X use Lib as Y\n"+op("Y.Box<I32>","a","a:X.Box<I32>"),dict(item=5),"5")
        self.assertEqual((self.root/"test.slb").read_bytes().count(b"Lib.Box<I32>"),1)

    def test_binary(self):
        self.write(BOX+op("Box<I32>","a","a:Box<I32>"))
        self.cli("build",self.src,"a.slb")
        raw=(self.root/"a.slb").read_bytes()
        field=Layout(raw).fields[0]
        for offset,change in [(field,struct.pack("<I",8)),(raw.index(b"I32"),b"XYZ"),
                              (raw.index(b"I32>")+3,b",")]:
            body=bytearray(raw[:-32])
            body[offset:offset+len(change)]=change
            (self.root/"bad.slb").write_bytes(body+hashlib.sha256(body).digest())
            self.cli("verify","bad.slb",rc=3)

    def test_uninstantiated(self):
        self.write(BOX)
        self.cli("check4",self.src)
        graph=json.loads(self.cli("graph",self.src))
        self.assertEqual(graph["recordTemplates"][0]["instances"],[])
        self.cli("build",self.src,"none.slb",rc=1)


if __name__=="__main__":
    unittest.main()
