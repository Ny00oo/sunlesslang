"""M4.15–M4.16 row reads, three-point sampling, resource and ownership checks."""
import errno
import json
from pathlib import Path
import random
import shutil
import struct
import unittest

import jsonschema
from partial import ReaderCase, MAX
from loading import failed, ready, slas
from texture import image


def triple(row,indices):
    return ready({key:dict(zip("rgba",row[4*i:4*i+4]))
                  for key,i in zip(("first","second","third"),indices)})


class Rows(ReaderCase):
    def validate(self,name,params,expected,count):
        for direct in (True,False):
            self.assertEqual(self.call(name,*params,source=direct),expected)
            self.assertEqual(self.stats["readers_opened"],1)
            self.assertEqual(self.stats["read_at_calls"],2)
            self.assertEqual(self.stats["direct_bytes"],28+4*count)
            self.assertEqual(self.stats["slice_bytes"],0)

    def test_whole(self):
        for y in range(2):
            row=self.file.read_bytes()[28+12*y:40+12*y]
            self.validate("ReadRow",[y],ready(dict(hex=row.hex())),3)

    def test_spans(self):
        row=self.file.read_bytes()[40:]
        for x,n in [(0,3),(1,2),(2,1),(3,0),(0,0)]:
            self.validate("ReadSpan",[1,x,n],ready(dict(hex=row[4*x:4*(x+n)].hex())),n)

    def test_order_and_repeat(self):
        row=self.file.read_bytes()[40:]
        for cols in [(2,0,1),(1,1,1),(2,1,2),(0,0,2)]:
            self.validate("SampleRow",[1,*cols],triple(row,cols),max(cols)-min(cols)+1)
            self.assertEqual(self.stats["views"],1)

    def test_differential(self):
        rng=random.Random(415)
        for w,h in [(1,1),(2,7),(33,11),(257,3)]:
            data=bytes(rng.randrange(256) for _ in range(w*h*4))
            self.file.write_bytes(image(w,h,data))
            for _ in range(3):
                y=rng.randrange(h)
                cols=[rng.randrange(w) for _ in range(3)]
                row=data[y*w*4:(y+1)*w*4]
                expected=triple(row,cols)
                self.validate("SampleRow",[y,*cols],expected,max(cols)-min(cols)+1)
                for key,x in zip(("first","second","third"),cols):
                    self.assertEqual(self.call("SamplePartial",x,y),ready(expected["values"][0][key]))

    def test_no_wrap(self):
        for name,params in [("ReadRow",[2]),("ReadRow",[MAX]),("ReadSpan",[0,2,2]),
                            ("ReadSpan",[1,MAX,0]),("ReadSpan",[1,1,MAX]),
                            ("ReadSpan",[2,0,0]),("SampleRow",[0,0,MAX,0]),
                            ("SampleRow",[0,3,3,3]),("SampleRow",[MAX,0,0,0])]:
            self.assertEqual(self.call(name,*params),failed(-15))
            self.assertEqual(self.stats["direct_bytes"],28)
            self.assertEqual(self.stats["read_at_calls"],1)

    def sparse(self,width):
        with self.file.open("wb") as stream:
            stream.write(slas(struct.pack("<4sII",b"RGBA",width,1),size=12+4*width,kind=2))
            stream.seek(28+4*(width-1))
            stream.write(b"last")

    def test_exact_limit(self):
        width=2097152
        self.sparse(width)
        self.validate("SampleRow",[0,width-1,0,1],
                      triple(b"last"+bytes(8),(0,1,2)),width)
        self.assertLess(self.stats["peak_bytes"],8*1024*1024+2048)

    def test_excess(self):
        width=2097153
        self.sparse(width)
        for name,args in [("ReadRow",[0]),("ReadSpan",[0,0,width]),("SampleRow",[0,0,1,width-1])]:
            self.assertEqual(self.call(name,*args),failed(-16))
            self.assertEqual(self.stats["read_at_calls"],1)
            self.assertEqual(self.stats["direct_bytes"],28)
        self.validate("ReadSpan",[0,width-1,1],ready(dict(hex=b"last".hex())),1)

    def test_large_offset(self):
        w=1073741820
        self.sparse(w)
        self.validate("SampleRow",[0,w-1,w-2,w-1],triple(bytes(4)+b"last",(1,0,1)),2)

    def test_change(self):
        row=self.file.read_bytes()[40:]
        (self.file.parent/"replacement").write_bytes(image(3,2,b"next"*6))
        self.assertEqual(self.call("SampleRow",1,2,1,0,fault="swap"),triple(row,(2,1,0)))
        self.assertEqual(self.call("ReadRow",1),ready(dict(hex=(b"next"*3).hex())))
        self.assertEqual(self.call("ReadSpan",0,0,2,fault="truncate"),failed(errno.ESTALE))

    def test_errors(self):
        self.assertEqual(self.call("ReadRow",0,path="missing"),failed(errno.ENOENT))
        self.assertEqual(self.call("SampleRow",0,1,1,1,path="../outside"),failed(errno.EACCES))
        self.assertEqual(self.call("ReadRow",1,fault="initial"),failed(errno.ENOMEM))
        self.file.write_bytes(image(3,2,b"x"))
        self.assertEqual(self.call("SampleRow",MAX,MAX,MAX,MAX),failed(-14))
        self.file.write_bytes(b"SL")
        self.assertEqual(self.call("ReadSpan",0,0,1),failed(-2))
        self.assertEqual(self.stats["direct_bytes"],2)
        p=self.cli("exec","app.slb","ReadRow","input","0",rc=5)
        self.assertIn(b"SL-F002",p.stderr)

    def test_reborrow(self):
        with self.src.open("a") as out:
            out.write("""
pub proc Again in [path:Text] read [] edit [] fx [fs.read] out Bool
  do
    run row:L.State<Bytes> := (ReadRow [(take path) 1] [] [])
  give (match (take row) [Failed [_] false] [Pending [] false]
    [Ready [buf] (and
      (eq (T.SampleBuffer 2 0 1 buf) (T.SampleBuffer 2 0 1 buf))
      (ne (T.SampleBuffer 2 0 1 buf) (T.SampleBuffer 0 1 2 buf)))])
end
""")
        self.assertTrue(self.call("Again",source=True))
        self.assertEqual(self.stats["read_at_calls"],2)
        self.assertEqual(self.stats["direct_bytes"],40)
        self.assertEqual(self.stats["views"],4)

    def test_contract(self):
        doc=json.loads(Path("docs/agent/rows.json").read_text())
        for op in doc["operations"]:
            name=op["name"] if op["module"]=="App" else op["module"]+"."+op["name"]
            d=json.loads(self.cli("describe",self.src,name).stdout)
            self.assertEqual(op,{k:d[k] for k in op})
            d["contract"]=json.loads(Path("spec/api/rules.json").read_text())[d["kind"]]
            jsonschema.validate(d,json.loads(Path("spec/api/index.schema.json").read_text()))

    def test_offline(self):
        self.cli("build",self.src,"again.slb")
        self.assertEqual((self.root/"app.slb").read_bytes(),(self.root/"again.slb").read_bytes())
        shutil.rmtree(self.src.parent)
        self.assertEqual(self.cli("verify","app.slb").stdout,b"OK SLB4\n")
        self.assertEqual(self.call("SampleRow",1,0,1,2),triple(self.file.read_bytes()[40:],(0,1,2)))


class Adaptive(ReaderCase):
    def setUp(self):
        super().setUp()
        self.row=bytes(range(36))
        self.file.write_bytes(image(9,1,self.row))

    def verify_colors(self,cols,row,y=0,**opts):
        self.assertEqual(self.call("SampleAdaptive",y,*cols,**opts),triple(row,cols))
        xs=set(cols)
        runs=sum(x-1 not in xs for x in xs)
        self.assertEqual(self.stats["read_at_calls"],1+runs)
        self.assertEqual(self.stats["direct_bytes"],28+4*len(xs))
        self.assertEqual(self.stats["readers_opened"],1)
        self.assertEqual(self.stats["slice_bytes"],0)

    def test_permutations(self):
        import itertools
        for points in [(0,1,2),(0,1,8),(0,7,8),(0,4,8),(0,0,8),(0,8,8),(8,8,8),(0,1,0)]:
            for cols in sorted(set(itertools.permutations(points))):
                self.verify_colors(cols,self.row)

    def test_source(self):
        for cols in [(4,2,3),(4,2,5),(8,4,0)]:
            self.verify_colors(cols,self.row,source=True)

    def test_random(self):
        rng=random.Random(416)
        data=bytes(rng.randrange(256) for _ in range(37*4*5))
        self.file.write_bytes(image(37,5,data))
        for _ in range(24):
            y=rng.randrange(5)
            cols=[rng.randrange(37) for _ in range(3)]
            self.verify_colors(cols,data[y*148:(y+1)*148],y)
            self.assertEqual(self.call("SampleRow",y,*cols),triple(data[y*148:],cols))

    def test_maximum(self):
        w=1073741820
        with self.file.open("wb") as stream:
            stream.write(slas(struct.pack("<4sII",b"RGBA",w,1),size=12+4*w,kind=2))
            stream.write(b"head")
            stream.seek(28+4*(w-1))
            stream.write(b"last")
        self.assertEqual(self.call("SampleAdaptive",0,w-1,w//2,0),triple(b"last"+bytes(4)+b"head",(0,1,2)))
        self.assertEqual(self.stats["direct_bytes"],40)
        self.assertEqual(self.stats["read_at_calls"],4)
        self.assertLess(self.stats["peak_bytes"],2048)
        self.assertEqual(self.call("SampleRow",0,w-1,w//2,0),failed(-16))

    def test_invalid(self):
        for args in [(MAX,0,2,8),(0,0,MAX,8),(0,MAX,MAX,MAX),(0,9,2,4),(1,0,1,8)]:
            self.assertEqual(self.call("SampleAdaptive",*args),failed(-15))
            self.assertEqual(self.stats["read_at_calls"],1)
            self.assertEqual(self.stats["direct_bytes"],28)

    def test_faults(self):
        for fault,calls in [("second_run",3),("third_run",4)]:
            self.assertEqual(self.call("SampleAdaptive",0,8,4,0,fault=fault),failed(errno.EIO))
            self.assertEqual(self.stats["read_at_calls"],calls)

    def test_pinned(self):
        (self.file.parent/"replacement").write_bytes(image(9,1,b"next"*9))
        self.verify_colors((8,0,4),self.row,fault="swap")
        self.verify_colors((8,0,4),b"next"*9)
        self.assertEqual(self.call("SampleAdaptive",0,0,4,8,fault="truncate"),failed(errno.ESTALE))

    def test_short(self):
        for fault in ("short","interrupt"):
            self.verify_colors((4,8,0),self.row,fault=fault)

    def test_bad_header(self):
        self.file.write_bytes(image(9,1,b"x"))
        self.assertEqual(self.call("SampleAdaptive",0,8,4,0),failed(-14))
        self.assertEqual(self.stats["read_at_calls"],1)

    def test_offline(self):
        shutil.rmtree(self.src.parent)
        self.verify_colors((4,8,0),self.row)

if __name__=="__main__":
    unittest.main()
