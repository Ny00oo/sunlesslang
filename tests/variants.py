"""M4.8 state types, matching, metadata and standalone modules."""
import hashlib
import json
from pathlib import Path
import unittest
import jsonschema
from records import DataCase, op, BOX

DEMO=Path("examples/variants").resolve()
APP=DEMO/"src/App.sun"
STATE="pub variant State types [T] [Pending [] Ready [item:T] Failed [code:I32]] end\n"
MATCH="(match s [Ready [x] x] [Pending [] 0] [Failed [n] n])"

class Variants(DataCase):
    def test_demo(self):
        self.cli("run",cwd=DEMO)
        self.cli("build",APP,"a.slb")
        self.cli("build",APP,"b.slb")
        self.assertEqual((self.root/"a.slb").read_bytes(),(self.root/"b.slb").read_bytes())
        for n,tag,values,width in [("0","Pending",[],0),("1","Ready",[dict(width=1024,height=512)],1024),
                                   ("404","Failed",[404],0)]:
            out=self.cli("run",APP,"Texture",n)
            self.assertEqual(json.loads(out),dict(tag=tag,values=values))
            self.assertEqual(out,self.cli("exec","a.slb","Texture",n))
            self.assertEqual(json.loads(self.cli("exec","a.slb","Width",n)),width)
        self.assertEqual(json.loads(self.cli("exec","a.slb","Label","ég")),dict(tag="Ready",values=["ég"]))

    def test_graph(self):
        g=json.loads(self.cli("graph",APP))
        jsonschema.validate(g,json.loads(Path("spec/api/graph.schema.json").read_text()))
        t,=g["variantTemplates"]
        self.assertEqual([a["name"] for a in t["arms"]],["Pending","Ready","Failed"])
        self.assertEqual(t["arms"][1]["fields"],[dict(name="item",type="T")])
        self.assertEqual({i["name"]:i["copy"] for i in t["instances"]},
                         {"Loading.State<Size<I32>>":True,"Loading.State<Text>":False})
        self.assertEqual(len(g["recordTemplates"]),1)

    def test_context(self):
        d=json.loads(self.cli("describe",APP,"Texture"))
        d["contract"]=json.loads(Path("spec/api/rules.json").read_text())["op"]
        jsonschema.validate(d,json.loads(Path("spec/api/index.schema.json").read_text()))
        s=d["layouts"][d["out"]]
        self.assertEqual(s["typeArguments"],["Size<I32>"])
        self.assertEqual(s["arms"][1]["fields"][0]["type"],"Size<I32>")

    def test_parameters(self):
        body="pub variant Event types [T U] [Both [a:U b:T] Empty []] end\n"
        self.evaluate(body+op("Event<I32,Bool>","(tag Event<I32,Bool> Both true 3)"),
                      dict(tag="Both",values=[True,3]))

    def test_nested(self):
        body=STATE+BOX+op("Box<State<Option<I32>>>",
            "(make Box<State<Option<I32>>> [item := (tag State<Option<I32>> Ready (tag Option<I32> Some 3))])")
        self.evaluate(body,dict(item=dict(tag="Ready",values=[dict(tag="Some",values=[3])])))

    def test_symbolic(self):
        body=STATE+"pub op Wrap types [T requires [Copy]] in [a:T] read [] edit [] fx [] out State<T> give (tag State<T> Ready a) end\n"
        self.evaluate(body+op("State<Bool>","(Wrap<Bool> true)"),dict(tag="Ready",values=[True]))
        self.reject(body.replace("Ready a","Ready 1"),"SL-T001")

    def test_text(self):
        expr='(match (tag State<Text> Ready "ég") [Ready [x] (take x)] [Failed [_] "err"] [Pending [] "wait"])'
        self.evaluate(STATE+op("Text",expr),"ég")

    def test_ownership(self):
        self.reject(STATE+op("State<Text>","(take s)","s:State<Text>","let a:State<Text> := (take s)"),"SL-M001")
        self.reject(STATE+BOX.replace("[T]","[T requires [Copy]]")+op("I32","1","s:Box<State<Text>>"),"SL-G002")

    def test_tags(self):
        for arg in ["Unknown","Ready","Pending 1","Ready true","Failed true","Ready 1 2"]:
            self.reject(STATE+op("State<I32>",f"(tag State<I32> {arg})"),"SL-T001")

    def test_exhaustive(self):
        self.reject(STATE+op("I32",MATCH.replace("[Pending [] 0]",""),"s:State<I32>"),"SL-T003")
        for bad in ["[Ready [y] y]","[Unknown [] 0]","[Pending [x] x]","[Pending [] true]"]:
            self.reject(STATE+op("I32",MATCH.replace("[Pending [] 0]",bad),"s:State<I32>"),"SL-T001")

    def test_declaration(self):
        self.reject(STATE.replace("Failed","Ready"),"SL-N002")
        self.reject(STATE.replace("item:T","item:T item:T"),"SL-N002")
        self.reject(STATE.replace("item:T","item:State<T>"),"SL-G004")
        self.reject(STATE+"record State [x:I32] end","SL-N002")

    def test_limits(self):
        self.reject(STATE+op("I32","0","s:State<I32,Bool>"),"SL-G001")
        self.reject(STATE.replace("[T]","[T requires [Integer]]")+op("I32","0","s:State<Text>"),"SL-G002")
        self.reject(STATE+op("I32","0","s:"+"State<"*17+"I32"+">"*17),"SL-V001")

    def test_modules(self):
        for m in ["A","B"]:
            (self.root/(m+".sun")).write_text("module "+m+"\n"+STATE)
        self.reject("use A as X use B as Y\n"+op("Y.State<I32>","s","s:X.State<I32>"),"SL-T001")
        self.reject("record Hidden [i:I32] end\n"+STATE.replace("code:I32","code:Hidden"),"SL-I009")

    def test_loader(self):
        self.write(STATE+op("State<I32>","(tag State<I32> Pending)"))
        self.cli("build",self.src,"a.slb")
        raw=(self.root/"a.slb").read_bytes()
        for before,after in [(b"I32>",b"XYZ>"),(b"I32>",b"I32,"),(b"Ready",b"1eady")]:
            body=raw[:-32].replace(before,after,1)
            self.assertNotEqual(body,raw[:-32])
            (self.root/"bad.slb").write_bytes(body+hashlib.sha256(body).digest())
            self.cli("verify","bad.slb",rc=3)

    def test_unused(self):
        self.write(STATE)
        g=json.loads(self.cli("graph",self.src))
        self.assertNotIn("recordTemplates",g)
        self.assertEqual(g["variantTemplates"][0]["instances"],[])
        self.cli("build",self.src,"none.slb",rc=1)

if __name__=="__main__":
    unittest.main()
