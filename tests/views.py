"""M4.11 scoped borrowing, verifier and differential pixel tests."""
import hashlib
import json
from pathlib import Path
import random
import struct
import unittest
import jsonschema
from loading import LoaderCase, READ, slas
from texture import image
from slb2 import Layout

PREFIX="module Loan\nuse std.view as V\nuse std.fs as Fs\n"
NONE="(tag Option<U64> None)"
MAX=2**64-1

class Views(LoaderCase):
    def setUp(self):
        super().setUp()
        self.loan=self.src.with_name("Loan.sun")

    def reject(self,source,code="SL-M004"):
        self.loan.write_text(PREFIX+source)
        d=json.loads(self.cli("check4","--json",self.loan,rc=1).stdout)
        jsonschema.validate(d,json.loads(Path("spec/diagnostics/report.schema.json").read_text()))
        self.assertIn(code,[e["code"] for e in d["diagnostics"]],d)

    def probe(self,body):
        (self.root/"loan.slb").unlink(missing_ok=True)
        self.loan.write_text(PREFIX+f"""
pub proc Read in [start:U64 size:U64 off:U64 n:U64] read [] edit [] fx [fs.read] out Option<U64>
  do
    run r:Result<Bytes,IoError> := (Fs.ReadAll ["sample.slas" 1048576] [] [])
  give (match (take r) [Err [_] {NONE}]
    [Ok [buf] (match (V.Open start size buf)
      [None [] {NONE}]
      [Some [v] (match (V.Sub off n v)
        [Some [part] {body}] [None [] {NONE}])])])
end
""")
        self.cli("build",self.loan,"loan.slb")

    def compare(self,params,expected):
        args=["Read",*map(str,params)]
        a=self.cli(*READ,"run",self.loan,*args).stdout
        b=self.cli(*READ,"exec","loan.slb",*args).stdout
        self.assertEqual(a,b)
        self.assertEqual(json.loads(b),dict(tag="None",values=[]) if expected is None else
                         dict(tag="Some",values=[expected]))

    def test_ranges(self):
        self.file.write_bytes(bytes(range(16)))
        self.probe("(tag Option<U64> Some (byteLength part))")
        for args,n in [((16,0,0,0),0),((4,8,8,0),0),((3,4,0,4),4),((3,4,3,2),None),
                       ((17,0,0,0),None),((1,16,0,0),None),((0,8,MAX,2),None),
                       ((MAX,1,0,0),None),((1,MAX,0,0),None),((0,8,1,MAX),None)]:
            self.compare(args,n)

    def test_empty(self):
        self.file.write_bytes(b"")
        self.probe("(V.At 0 part)")
        self.compare((0,0,0,0),None)

    def test_nested_reads(self):
        data=bytes(range(64))
        self.file.write_bytes(data)
        for op,width,order in [("At",1,"big"),("ReadU32LE",4,"little"),("ReadU32BE",4,"big")]:
            self.probe(f"(V.{op} 1 part)")
            self.compare((8,13,4,1+width),int.from_bytes(data[13:13+width],order))
            self.compare((8,13,4,width),None)
            self.compare((8,13,12,1),None)

    def test_random(self):
        rng=random.Random(411)
        self.file.write_bytes(bytes(range(32)))
        self.probe("(V.At 0 part)")
        for _ in range(25):
            a,n,b,m=[rng.randrange(k) for k in (34,23,9,10)]
            self.compare((a,n,b,m),a+b if a+n<=32 and b+m<=n and m else None)

    def test_no_escape(self):
        for body in ["record Bad [v:ByteView] end","variant Bad [A [v:ByteView]] end",
                     "op Bad in [v:ByteView] read [] edit [] fx [] out U64 give 0 end",
                     "op Bad in [] read [v:ByteView] edit [] fx [] out ByteView give v end",
                     "op Bad in [] read [v:Option<ByteView>] edit [] fx [] out I32 give 0 end",
                     "op Bad in [b:Bytes] read [] edit [] fx [] out Option<ByteView> give (V.Open 0 1 b) end",
                     "op Bad in [] read [] edit [] fx [] out I32 let v:ByteView := 1 give 0 end"]:
            self.reject(body)

    def test_owner(self):
        for expr in ["(byteLength (take b))","(byteLength (take v))",
                     "(match (V.Sub 0 0 v) [Some [p] (byteLength (take b))] [None [] 0])"]:
            self.reject("op Bad in [b:Bytes] read [] edit [] fx [] out U64 "
                        "give (match (V.Open 0 1 b) [Some [v] "+expr+"] [None [] 0]) end")

    def test_borrow_ends(self):
        self.loan.write_text(PREFIX+"""pub op Keep in [b:Bytes] read [] edit [] fx [] out Bytes
          let n:U64 := (match (V.Open 0 1 b) [Some [v] (byteLength v)] [None [] 0])
          give (take b) end""")
        self.cli("build",self.loan,"keep.slb")
        self.cli("verify","keep.slb")

    def test_moved(self):
        self.reject("op Bad in [b:Bytes] read [] edit [] fx [] out U64 let c:Bytes := (take b) "
                    "give (match (V.Open 0 1 b) [Some [v] (byteLength v)] [None [] 0]) end","SL-M001")

    def test_direct_match(self):
        self.reject("op Bad in [b:Bytes] read [] edit [] fx [] out Bool "
                    "give (eq (V.Open 0 0 b) (V.Open 0 0 b)) end")
        self.reject("op Bad in [b:Bytes] read [] edit [] fx [] out U64 "
                    "give (match (if true (V.Open 0 0 b) (V.Open 0 1 b)) "
                    "[Some [v] (byteLength v)] [None [] 0]) end")

    def test_verifier(self):
        self.probe("(V.At 0 part)")
        raw=(self.root/"loan.slb").read_bytes()
        table=Layout(raw)
        start,sub,at=[table.find(n) for n in (41,42,43)]
        for offset,word in [(start,42),(sub,41),(at,33),(at,46),
                            (start+4,struct.unpack_from("<I",raw,at+4)[0]),
                            (at+4,struct.unpack_from("<I",raw,start+4)[0]),
                            (raw.index(b"ByteView")+8,3)]:
            body=bytearray(raw[:-32])
            struct.pack_into("<I",body,offset,word)
            (self.root/"bad.slb").write_bytes(body+hashlib.sha256(body).digest())
            self.cli("verify","bad.slb",rc=3)
            self.cli(*READ,"exec","bad.slb","Read","0","0","0","0",rc=3)

    def test_pixels(self):
        for data in [b"",slas(),slas(b"x",kind=2),slas(b"bad!"*3,kind=2),slas(flags=1),
                     image(0,1),image(2,1,b"x"),image(1,1,b"RGBA"),image(5,2,bytes(range(40)))]:
            self.file.write_bytes(data)
            for x in ["0","4","5"]:
                args=["sample.slas",x,"0"]
                a=self.cli(*READ,"exec","app.slb","Sample",*args)
                b=self.cli(*READ,"exec","app.slb","SampleOwned",*args)
                self.assertEqual(a.stdout,b.stdout)

    def test_contract(self):
        doc=json.loads(Path("docs/agent/views.json").read_text())
        for op in doc["operations"]:
            d=json.loads(self.cli("describe",self.src,"std.view."+op["name"]).stdout)
            self.assertEqual(op,{k:d[k] for k in op})
            d["contract"]=json.loads(Path("spec/api/rules.json").read_text())["op"]
            jsonschema.validate(d,json.loads(Path("spec/api/index.schema.json").read_text()))
            self.assertEqual(d["layouts"]["ByteView"]["kind"],"view")

if __name__=="__main__":
    unittest.main()
