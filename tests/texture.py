"""M4.10 differential checks of the Sunless RGBA8 decoder."""
import errno
import json
from pathlib import Path
import random
import shutil
import struct
import unittest

from loading import LoaderCase, DEMO, READ, ready, failed, slas


def image(w,h,pixels=b"",kind=2):
    return slas(struct.pack("<4sII",b"RGBA",w,h)+pixels,kind=kind,ident=42)


def color(pixel):
    return ready(dict(zip("rgba",pixel)))


class Texture(LoaderCase):
    def check(self,*xy,path="sample.slas"):
        args=["Sample" if xy else "LoadTexture",path,*map(str,xy)]
        a=self.cli(*READ,"run",self.src,*args)
        b=self.cli(*READ,"exec","app.slb",*args)
        self.assertEqual(a.stdout,b.stdout)
        return json.loads(a.stdout)

    def test_grid(self):
        rows=bytes.fromhex("ff0000ff 00ff0080 0000ff00 01020304 10203040 ffffffff")
        self.file.write_bytes((DEMO/"data/grid.slas").read_bytes())
        self.assertEqual(self.file.read_bytes(),image(3,2,rows))
        self.assertEqual(self.check(),ready(dict(tag="RGBA8",values=[42,3,2,{"hex":rows.hex()}])))
        for i in range(6):
            self.assertEqual(self.check(i%3,i//3),color(rows[i*4:i*4+4]))

    def test_reference(self):
        rng=random.Random(410)
        for w,h in [(1,1),(1,9),(8,1),(7,5),(256,3)]:
            data=bytes(rng.randrange(256) for _ in range(w*h*4))
            self.file.write_bytes(image(w,h,data))
            for x,y in [(0,0),(w-1,h-1),(rng.randrange(w),rng.randrange(h))]:
                start=4*(w*y+x)
                self.assertEqual(self.check(x,y),color(data[start:start+4]))

    def test_kind(self):
        for kind in (1,3):
            self.file.write_bytes(image(1,1,b"abcd",kind))
            self.assertEqual(self.check(),failed(-10))
            self.assertEqual(self.both()["tag"],"Ready")
        self.file.write_bytes(image(1,1,b"abcd",0))
        self.assertEqual(self.check(),failed(-5))

    def test_header(self):
        for n in range(12):
            self.file.write_bytes(slas(b"x"*n,kind=2))
            self.assertEqual(self.check(),failed(-11))
        self.file.write_bytes(slas(b"BGRA"+bytes(8),kind=2))
        self.assertEqual(self.check(),failed(-12))

    def test_dimensions(self):
        big=2**32-1
        for w,h in [(0,0),(0,1),(1,0),(big,big),(1,big),(big,1),(262138,1),(512,512)]:
            self.file.write_bytes(image(w,h))
            self.assertEqual(self.check(),failed(-13))
            self.assertEqual(self.check(0,0),failed(-13))

    def test_length(self):
        for n in [0,1,7,9,12]:
            self.file.write_bytes(image(2,1,bytes(n)))
            self.assertEqual(self.check(),failed(-14))
            self.assertEqual(self.check(3,1),failed(-14))
        self.file.write_bytes(image(1,1,b"abcd")[:-1])
        self.assertEqual(self.check(),failed(-8))

    def test_boundary(self):
        data=bytes(262136*4)+b"last"
        self.file.write_bytes(image(262137,1,data))
        self.assertEqual(self.file.stat().st_size,1048576)
        self.assertEqual(self.check(262136,0),color(b"last"))
        self.file.write_bytes(image(262138,1,data+b"more"))
        self.assertEqual(self.check(),failed(errno.EFBIG))

    def test_coordinate(self):
        self.file.write_bytes(image(3,2,bytes(24)))
        for xy in [(3,0),(2,2),(2**64-1,0),(0,2**64-1)]:
            self.assertEqual(self.check(*xy),failed(-15))

    def test_io(self):
        self.assertEqual(self.check(0,0),failed(errno.ENOENT))
        self.assertEqual(self.check(path="../sample.slas"),failed(errno.EACCES))
        for mode,src in [("run",self.src),("exec","app.slb")]:
            p=self.cli(mode,src,"Sample","sample.slas","0","0",rc=5)
            self.assertIn(b"SL-F002",p.stderr)
            self.assertFalse(p.stdout)

    def test_pending(self):
        with self.src.open("a") as out:
            out.write("\npub op Wait in [] read [] edit [] fx [] out L.State<T.Color> "
                      "give (T.Sample (T.Decode (tag L.State<A.Asset> Pending)) 0 0) end\n")
        self.assertEqual(json.loads(self.cli("run",self.src,"Wait").stdout),dict(tag="Pending",values=[]))

    def test_reuse(self):
        self.file.write_bytes(image(2,1,b"abcdefgh"))
        with self.src.open("a") as out:
            out.write("""
pub record Pair [first:L.State<T.Color> last:L.State<T.Color>] end
pub proc Twice in [] read [] edit [] fx [fs.read] out L.State<Pair>
  do
    run s:L.State<T.Texture> := (LoadTexture ["sample.slas"] [] [])
  give (match (take s)
    [Pending [] (tag L.State<Pair> Pending)]
    [Failed [n] (tag L.State<Pair> Failed n)]
    [Ready [tex] (match (take tex)
      [RGBA8 [_ w h buf] (tag L.State<Pair> Ready (make Pair [
        first := (T.Pixel 0 0 w h buf)
        last := (T.Pixel 1 0 w h buf)]))])])
end
""")
        self.cli("build",self.src,"pair.slb")
        result=self.cli(*READ,"exec","pair.slb","Twice")
        self.assertEqual(json.loads(result.stdout),ready(dict(first=color(b"abcd"),last=color(b"efgh"))))

    def test_move(self):
        self.src.write_text(self.src.read_text().replace("  give (T.Sample",
            "    let prior:L.State<T.Color> := (T.Sample (take texture) x y)\n  give (T.Sample"))
        d=json.loads(self.cli("check4","--json",self.src,rc=1).stdout)
        self.assertIn("SL-M001",[e["code"] for e in d["diagnostics"]])

    def test_offline(self):
        self.file.write_bytes(image(1,1,b"1234"))
        self.cli("build",self.src,"again.slb")
        self.assertEqual((self.root/"app.slb").read_bytes(),(self.root/"again.slb").read_bytes())
        shutil.rmtree(self.src.parent)
        self.assertEqual(self.cli("verify","app.slb").stdout,b"OK SLB4\n")
        p=self.cli(*READ,"exec","app.slb","Sample","sample.slas","0","0")
        self.assertEqual(json.loads(p.stdout),color(b"1234"))

    def test_contract(self):
        doc=json.loads(Path("docs/agent/texture.json").read_text())
        spec=json.loads(Path(doc["spec"]).read_text())
        sample=spec["sample"]
        self.assertEqual(Path(sample["path"]).read_bytes(),
                         image(sample["width"],sample["height"],bytes.fromhex(sample["rgbaHex"])))
        self.assertEqual(spec["pixels"]["maxCount"],(1048576-16-12)//4)
        for entry in doc["operations"]:
            d=json.loads(self.cli("describe",self.src,entry["name"]).stdout)
            self.assertEqual(entry,{k:d[k] for k in entry})
            self.assertEqual(d["fx"],["fs.read"])

if __name__=="__main__":
    unittest.main()
