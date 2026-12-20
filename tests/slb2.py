"""Independent SLB2 framing checks and end-to-end loader tests."""
import hashlib
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

EXE = Path(os.getenv("SUNLESS","./sunless")).resolve()
DEMO = Path("examples/m3.sun").resolve()


def run(*args, status=0, cwd=None):
    p = subprocess.run([EXE,*map(str,args)], cwd=cwd, timeout=6,
                       capture_output=True,env=dict(os.environ,SUNLESS_AUDIT="1"))
    if p.returncode!=status or b"Sanitizer" in p.stderr or b"runtime error:" in p.stderr:
        raise AssertionError((args,p.returncode,p.stdout,p.stderr))
    return p


class Layout:
    """Find field positions independently of the C decoder."""
    def __init__(self, raw):
        assert raw[:4] in (b"SLB2", b"SLB3", b"SLB4") and hashlib.sha256(raw[:-32]).digest()==raw[-32:]
        self.raw=raw
        self.i=4
        nf,nc,nt=self.word(),self.word(),self.word()
        self.effects=[]
        self.fields=[]
        self.ins=[]
        for _ in range(8,nt):
            self.string()
            self.word()
            for _ in range(self.word()):
                self.string()
                for _ in range(self.word()):
                    self.string()
                    self.fields.append(self.i)
                    self.word()
        for _ in range(nf):
            self.string()
            self.word()
            params,reads,slots=self.word(),self.word(),self.word()
            self.word()
            if raw[:4] in (b"SLB3",b"SLB4"):
                self.effects.append(self.i)
                self.word()
            self.i+=4*slots
            for _ in range(params-reads):
                self.string()
        for _ in range(nc):
            offset=self.i
            code=self.word()
            self.i+=12
            op=None
            if code==24:
                op=self.word()
                self.i+=8
                n=self.word()
                self.i+=8*n
                if op==32:
                    self.i+=8
                if op==33:
                    self.string()
            if code==28:
                self.i+=12
            self.ins.append((code,op,offset))
        assert self.i==len(raw)-32

    def word(self):
        n=struct.unpack_from("<I",self.raw,self.i)[0]
        self.i+=4
        return n

    def string(self):
        n=self.word()
        self.i+=n

    def find(self,code,op=None):
        return next(pos for k,v,pos in self.ins if k==code and v==op)


class Modules(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name)
        self.module=self.root/"module.slb"
        run("build",DEMO,self.module)
        self.raw=self.module.read_bytes()
        self.layout=Layout(self.raw)

    def rejected(self,data):
        self.module.write_bytes(data)
        for args in [("verify",self.module),("exec",self.module,"Default","true")]:
            p=run(*args,status=3)
            self.assertEqual(p.stdout,b"")
            self.assertIn(b"SL-B001",p.stderr)

    def mutate(self,offset,value,raw=None):
        b=bytearray((raw or self.raw)[:-32])
        struct.pack_into("<I",b,offset,value)
        self.rejected(b+hashlib.sha256(b).digest())

    def test_isolated_all_entries(self):
        # The source copy never exists in the execution directory.
        inputs=[("Integrate","0.5","4,-2,6","10,20,30"),("Precision","1.25","2.125"),
                ("Distance","true"),("Distance","false"),("Default","true"),("Default","false"),
                ("Validate","false"),("Checked","true"),("Checked","false"),("Size","fény"),("Transfer","é🌑")]
        self.assertEqual(list(self.root.iterdir()),[self.module])
        for args in inputs:
            direct=run("run",DEMO,*args)
            saved=run("exec",self.module.name,*args,cwd=self.root)
            self.assertEqual((direct.stdout,direct.stderr),(saved.stdout,saved.stderr))
            self.assertIn(b"live_bytes=0",saved.stderr)

    def test_source_deleted(self):
        src=self.root/"old.sun"
        src.write_text('module Secret # OMIT_THIS_COMMENT\nop Echo in [] read [] edit [] fx [] out Text give "árvíz" end')
        out=self.root/"new.slb"
        run("build",src,out)
        src.unlink()
        self.assertNotIn(b"OMIT_THIS_COMMENT",out.read_bytes())
        self.assertNotIn(b"module Secret",out.read_bytes())
        self.assertEqual(run("exec",out.name,"Echo",cwd=self.root).stdout.decode(),'"árvíz"\n')

    def test_determinism(self):
        run("build",DEMO,self.module,status=2)
        self.assertEqual(self.module.read_bytes(),self.raw)
        run("build",DEMO,self.root/"other.slb")
        self.assertEqual((self.root/"other.slb").read_bytes(),self.raw)

    def test_slb1_exact(self):
        out=self.root/"old.slb"
        run("build","examples/m2.sun",out)
        self.assertEqual(out.read_bytes(),Path("examples/m2.slb").read_bytes())
        self.assertEqual(run("verify",out).stdout,b"OK SLB1\n")
        self.assertEqual(run("exec",out,"Factorial",5).stdout,b"120\n")

    def test_bounds_and_checksum(self):
        for raw in (self.raw[:-7],self.raw+b"!",self.raw[:16],b"!"+self.raw[1:]):
            self.rejected(raw)
        for pos,n in [(0,0x33424c53),(12,129),(16,0xffffffff),(self.layout.fields[0],8)]:
            self.mutate(pos,n)
        body=self.raw[:-32]+b"trailing"
        self.rejected(body+hashlib.sha256(body).digest())

    def test_descriptor_errors(self):
        get=self.layout.find(24,37)
        make=self.layout.find(24,34)
        for pos,n in [(get+4,0xffffffff),(get+16,99),(get+20,0),(get+24,15),
                      (get+28,18),(get+32,999),(make+36,1),(make+44,0)]:
            self.mutate(pos,n)

    def test_tag_proof(self):
        p=self.layout.find(28)
        self.mutate(p+16,0xffffffff)
        self.mutate(p+20,17)
        self.mutate(p+24,1)
        self.mutate(self.layout.find(29),30)
        self.mutate(self.layout.find(27)+4,1)

    def test_move_from_empty_slot(self):
        p=self.layout.find(25)
        self.mutate(p+4,1)

    def test_bad_text(self):
        p=self.layout.find(24,33)
        self.mutate(p+32,0xffffffff)
        self.mutate(p+36,0xffffffff)
        self.mutate(p+36,0)

    def test_native_f32_bits(self):
        source=self.root/"literal.sun"
        source.write_text("module Values op F in [] read [] edit [] fx [] out F32 give 0.125 end")
        out=self.root/"literal.slb"
        run("build",source,out)
        data=out.read_bytes()
        i=Layout(data).find(24,32)
        self.assertEqual(data[i+32:i+40],struct.pack("<fI",0.125,0))
        self.mutate(i+36,1,data)
        self.mutate(i+32,0x7f800000,data)

    def test_branch_payloads(self):
        source=self.root/"branches.sun"
        source.write_text("""module Arms
        variant V [A [x:I32] B [n:I32] C [z:I32]] end
        op X in [] read [] edit [] fx [] out I32
          give (match (tag V B 9) [C [c] c] [A [a] a] [B [b] b]) end""")
        run("build",source,self.root/"arms.slb")
        self.assertEqual(run("exec",self.root/"arms.slb","X").stdout,b"9\n")


if __name__=="__main__":
    unittest.main(verbosity=2)
