"""M4.12 exercise the production ReadAll implementation with controlled file events."""
import errno
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

EXE=Path(os.environ.get("SUNLESS","./sunless")).resolve()
WRAPPED=Path(".tmp/read-faults").resolve()
SRC=Path("examples/assets/src/Assets.sun").resolve()
CEILING=8*1024*1024


class DirectRead(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        (self.root/"data").mkdir()
        self.file=self.root/"data/input"
        self.data=b"\x00\xffab\x00c"
        self.file.write_bytes(self.data)
        subprocess.run([EXE,"build",SRC,"assets.slb"],cwd=self.root,check=True)

    def invoke(self,limit=CEILING,size=None,fault=None,err=None,entry="Load"):
        env=dict(os.environ,SUNLESS_AUDIT="1",SUNLESS_PROFILE="1")
        if size is not None:
            env["STAT_SIZE"]=str(size)
        if size is not None or fault:
            env["READ_FAULT"]=fault or "stale"
            exe=WRAPPED
        else:
            exe=EXE
        p=subprocess.run([exe,"--allow-read","data","exec","assets.slb",entry,"input",str(limit)],
                         cwd=self.root,env=env,capture_output=True,timeout=10)
        self.assertEqual(p.returncode,0,p.stderr[:500])
        self.assertNotIn(b"Sanitizer",p.stderr)
        self.assertNotIn(b"runtime error:",p.stderr)
        counters={k:int(v) for k,v in re.findall(r"(\w+)=(\d+)",p.stderr.decode())}
        self.assertEqual(counters["live_bytes"],0)
        self.assertEqual(counters["allocations"],counters["releases"])
        result=json.loads(p.stdout)
        if err:
            self.assertEqual(result,dict(tag="Err",values=[{"code":err}]))
        elif entry=="Load":
            self.assertEqual(result,dict(tag="Ok",values=[{"hex":self.data.hex()}]))
        else:
            self.assertEqual(result,dict(tag="Ok",values=[len(self.data)]))
        return counters

    def test_exact(self):
        m=self.invoke(len(self.data))
        self.assertEqual((m["direct_bytes"],m["probe_bytes"],m["file_resizes"]),(6,0,0))

    def test_short_reads(self):
        self.assertEqual(self.invoke(fault="short")["direct_bytes"],6)

    def test_interrupted_data_and_probe(self):
        self.assertEqual(self.invoke(fault="interrupt")["direct_bytes"],6)

    def test_eio_after_partial(self):
        self.assertEqual(self.invoke(fault="error",err=errno.EIO)["direct_bytes"],2)

    def test_growing(self):
        for size in (0,1,5):
            m=self.invoke(6,size=size)
            self.assertEqual((m["direct_bytes"],m["probe_bytes"],m["file_resizes"]),(5,1,1))

    def test_shrinking(self):
        self.assertEqual(self.invoke(size=512)["file_resizes"],1)
        self.data=b""
        self.file.write_bytes(self.data)
        self.assertEqual(self.invoke(size=8)["direct_bytes"],0)

    def test_multiple_growth_steps(self):
        self.data=bytes(range(256))*520
        self.file.write_bytes(self.data)
        m=self.invoke(size=0)
        self.assertEqual(m["probe_bytes"],3)
        self.assertEqual(m["direct_bytes"]+m["probe_bytes"],len(self.data))
        self.assertEqual(m["file_resizes"],4)

    def test_growth_over_limit(self):
        for size,limit in [(0,0),(1,3),(5,5)]:
            m=self.invoke(limit,size=size,err=errno.EFBIG)
            self.assertEqual(m["direct_bytes"]+m["probe_bytes"],limit+1)

    def test_stat_rejects(self):
        for size in [-1,7]:
            m=self.invoke(6,size=size,err=errno.EFBIG)
            self.assertEqual(m["direct_bytes"]+m["probe_bytes"],0)

    def test_no_memory(self):
        self.invoke(fault="initial",err=errno.ENOMEM)
        self.invoke(size=2,fault="resize",err=errno.ENOMEM)
        self.invoke(size=20,fault="resize",err=errno.ENOMEM)

    def test_vm_quota(self):
        # Four 8 MiB buffers plus descriptors cannot fit in the 32 MiB VM heap.
        with self.file.open("wb") as stream:
            stream.truncate(CEILING)
        src=self.root/"Quota.sun"
        src.write_text("""module Quota
use std.fs as Fs
pub proc Size in [path:Text limit:U64] read [] edit [] fx [fs.read] out Result<U64,IoError>
  do
    try a:Bytes := (Fs.ReadAll ["input" limit] [] [])
    try b:Bytes := (Fs.ReadAll ["input" limit] [] [])
    try c:Bytes := (Fs.ReadAll ["input" limit] [] [])
    try d:Bytes := (Fs.ReadAll [(take path) limit] [] [])
  give (tag Result<U64,IoError> Ok (add (add (byteLength a) (byteLength b)) (add (byteLength c) (byteLength d))))
end
""")
        (self.root/"assets.slb").unlink()
        subprocess.run([EXE,"build",src,"assets.slb"],cwd=self.root,check=True)
        counters=self.invoke(entry="Size",err=errno.ENOMEM)
        self.assertEqual(counters["direct_bytes"],3*CEILING)
        self.assertLessEqual(counters["peak_bytes"],32*1024*1024)

    def test_exact_ceiling(self):
        self.data=bytes(CEILING)
        self.file.write_bytes(self.data)
        src=self.root/"Limit.sun"
        src.write_text("""module Limit
use std.fs as Fs
pub proc Size in [path:Text limit:U64] read [] edit [] fx [fs.read] out Result<U64,IoError>
  do
    try buf:Bytes := (Fs.ReadAll [(take path) limit] [] [])
  give (tag Result<U64,IoError> Ok (byteLength buf))
end
""")
        (self.root/"assets.slb").unlink()
        subprocess.run([EXE,"build",src,"assets.slb"],cwd=self.root,check=True)
        m=self.invoke(2**64-1,entry="Size")
        self.assertEqual(m["direct_bytes"],CEILING)
        self.assertLess(m["peak_bytes"],CEILING+1024)
        with self.file.open("ab") as f:
            f.write(b"x")
        self.invoke(2**64-1,entry="Size",err=errno.EFBIG)


if __name__=="__main__":
    unittest.main()
