"""Streaming contracts through the compiled guest API."""
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM, WIN

SOURCE = """module StreamTest
use std.console.resources as R
use std.fs as Fs

proc Check in [mode:I32] read [] edit [] fx [fs.read console.write] out Result<I32,IoError>
  do
    try a:Bytes := (Fs.ReadAll ["a.bin" 200000] [] [])
    try b:Bytes := (Fs.ReadAll ["b.bin" 200000] [] [])
    try c:Bytes := (Fs.ReadAll ["c.bin" 200000] [] [])
    run invalid:Bool := (R.StreamBudget [262144 33 1] [] [])
    run zero:Bool := (R.StreamBudget [262144 1 0] [] [])
    run configured:Bool := (R.StreamBudget [262144 1 100] [] [])
    when (or invalid (or zero (not configured))) do return (tag Result<I32,IoError> Ok 1) end
    when (eq mode 3) do
      try mesh:Bytes := (Fs.ReadAll ["indexed.bin" 8192] [] [])
      run model:I32 := (R.IndexedMeshAsync [3 257] [mesh] [])
      run queuedMesh:Bool := (R.Preload [model 120] [] [])
      run copyStep:I32 := (R.StreamStep [] [] [])
      run firstFaces:I32 := (R.StreamStep [] [] [])
      run intermediate:I32 := (R.LoadProgress [model] [] [])
      run lastFace:I32 := (R.StreamStep [] [] [])
      run failed:I32 := (R.LoadStatus [model] [] [])
      run rejected:I32 := (R.Activate [model] [] [])
      run released:I32 := (R.UsedBytes [] [] [])
      when (or (lt intermediate 1) (gt intermediate 99)) do return (tag Result<I32,IoError> Ok 11) end
      when (or (ne failed -2) (ne rejected 0)) do return (tag Result<I32,IoError> Ok 12) end
      return (tag Result<I32,IoError> Ok released)
    end
    run x:I32 := (R.BufferAsync [] [a] [])
    run idle:I32 := (R.StreamStep [] [] [])
    run start:I32 := (R.UsedBytes [] [] [])
    run bad:Bool := (R.Preload [x 256] [] [])
    run ok:Bool := (R.Preload [x 0] [] [])
    run step:I32 := (R.StreamStep [] [] [])
    run part:I32 := (R.LoadProgress [x] [] [])
    run early:I32 := (R.Activate [x] [] [])
    when (or bad (or (ne idle 0) (ne start 0))) do return (tag Result<I32,IoError> Ok 2) end
    when (or (ne early 0) (or (ne step 1) (not ok))) do return (tag Result<I32,IoError> Ok 3) end
    when (eq mode 1) do
      when (or (lt part 1) (gt part 99)) do return (tag Result<I32,IoError> Ok 4) end
      run nextStep:I32 := (R.StreamStep [] [] [])
      run complete:I32 := (R.LoadProgress [x] [] [])
      when (ne complete 100) do return (tag Result<I32,IoError> Ok 5) end
    end
    when (eq mode 2) do
      run shrink:Bool := (R.StreamBudget [32 1 1] [] [])
      run cancel:Bool := (R.CancelLoad [x] [] [])
      run remaining:I32 := (R.UsedBytes [] [] [])
      run stale:I32 := (R.LoadProgress [x] [] [])
      when (or shrink (not cancel)) do return (tag Result<I32,IoError> Ok 6) end
      return (tag Result<I32,IoError> Ok (if (and (eq remaining 0) (eq stale -1)) 0 7))
    end
    run ax:I32 := (R.AwaitLoad [x] [] [])
    run y:I32 := (R.BufferAsync [] [b] [])
    run by:I32 := (R.AwaitLoad [y] [] [])
    run z:I32 := (R.BufferAsync [] [c] [])
    run queued:Bool := (R.Preload [z 255] [] [])
    run blocked:I32 := (R.StreamStep [] [] [])
    run releasedA:Bool := (R.Release [ax] [] [])
    run releasedB:Bool := (R.Release [by] [] [])
    when (or (ne blocked 0) (not (and releasedA releasedB))) do return (tag Result<I32,IoError> Ok 8) end
    run hit:I32 := (R.BufferAsync [] [a] [])
    run again:I32 := (R.Activate [hit] [] [])
    run freed:Bool := (R.Release [again] [] [])
    run cz:I32 := (R.AwaitLoad [z] [] [])
    run lastByte:I32 := (R.BufferByte [cz 131071] [] [])
    run warm:I32 := (R.BufferAsync [] [a] [])
    run cold:I32 := (R.BufferAsync [] [b] [])
    run retained:I32 := (R.LoadStatus [warm] [] [])
    run evicted:I32 := (R.LoadStatus [cold] [] [])
    when (or (ne lastByte 3) (not freed)) do return (tag Result<I32,IoError> Ok 9) end
  give (tag Result<I32,IoError> Ok (if (and (eq retained 1) (eq evicted 0)) 0 10))
end

pub proc Main in [mode:I32] read [] edit [] fx [fs.read console.write] out I32
  do
    run answer:Result<I32,IoError> := (Check [mode] [] [])
  give (match answer [Ok [status] status] [Err [err] -1])
end
"""

class Streaming(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.folder=Path(temp.name)
        for i,name in enumerate('abc',1):
            (cls.folder/(name+'.bin')).write_bytes(bytes([i])*131072)
        # The out-of-range index belongs to the second validation slice.
        (cls.folder/'indexed.bin').write_bytes(bytes(36+256*16)+bytes([3])+bytes(15))
        (cls.folder/'StreamTest.sun').write_bytes(SOURCE.encode())
        (cls.folder/'Streaming.sun').write_bytes((ROOT/'examples/Streaming.sun').read_bytes())
        for name in ('StreamTest','Streaming'):
            sp.run([CLI,'build',name+'.sun',*(['-o'] if WIN else []),name+'.slb'],
                   cwd=cls.folder,check=True,timeout=60)

    def invoke(self,mode,threads):
        flags=['--single-thread'] if threads==1 else ['--threads',str(threads)]
        args=['exec','Streaming.slb','Main'] if mode is None else [
            '--allow-read','.','exec','StreamTest.slb','Main',str(mode)]
        p=sp.run([VM,*flags,'--allow','console.write',*args],cwd=self.folder,timeout=30,
                 capture_output=True,env=dict(os.environ,SUNLESS_AUDIT='1'))
        self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),(mode,threads,p.stderr))
        self.assertIn(b'live_bytes=0',p.stderr)

    def test_priority_and_reactivation(self):
        for n in (1,2,4): self.invoke(None,n)

    def test_exact_slices(self):
        self.invoke(1,1)

    def test_late_mesh_failure(self):
        self.invoke(3,1)

    def test_lazy_and_lru(self):
        for n in (2,4): self.invoke(0,n)

    def test_cancel_and_limits(self):
        for n in (1,4): self.invoke(2,n)

if __name__=='__main__':
    unittest.main()
