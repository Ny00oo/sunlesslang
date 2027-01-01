"""Pending and active cache entries through the actual guest adapter."""
import os
import struct
import subprocess as sp
import tempfile
import unittest
from pathlib import Path
from m19_1_cpu import ROOT, CLI, VM, WIN

SOURCE = """module AssetTest
use std.console.resources as R
use std.fs as Fs

proc Check in [mode:I32] read [] edit [] fx [fs.read console.write] out Result<I32,IoError>
  do
    try a:Bytes := (Fs.ReadAll ["a.bin" 8388608] [] [])
    try b:Bytes := (Fs.ReadAll ["a.bin" 8388608] [] [])
    when (eq mode 3) do
      for i from 0 until 32 do
        run request:I32 := (R.TextureAsync [1 1] [a] [])
        when (eq request 0) do return (tag Result<I32,IoError> Ok 9) end
      end
      run extra:I32 := (R.TextureAsync [1 1] [a] [])
      run size:I32 := (R.UsedBytes [] [] [])
      return (tag Result<I32,IoError> Ok (if (and (eq extra 0) (eq size 4)) 0 10))
    end
    run x:I32 := (R.TextureAsync [1 1] [a] [])
    run y:I32 := (R.TextureAsync [1 1] [b] [])
    run used:I32 := (R.UsedBytes [] [] [])
    when (eq mode 1) do return (tag Result<I32,IoError> Ok (if (and (eq x 0) (eq used 0)) 0 1)) end
    when (or (eq x y) (ne used 4)) do return (tag Result<I32,IoError> Ok 2) end
    run tex:I32 := (R.Texture [1 1] [a] [])
    run released:Bool := (R.Release [tex] [] [])
    run invalid:Bool := (R.Release [tex] [] [])
    run ready:I32 := (R.LoadStatus [x] [] [])
    run activated:I32 := (R.Activate [x] [] [])
    run stale:I32 := (R.LoadStatus [x] [] [])
    run cancelled:Bool := (R.CancelLoad [y] [] [])
    run again:Bool := (R.CancelLoad [y] [] [])
    run gone:Bool := (R.Release [activated] [] [])
    run left:I32 := (R.UsedBytes [] [] [])
    when (or invalid (or again (ne tex activated))) do return (tag Result<I32,IoError> Ok 3) end
    when (not (and released (and gone cancelled))) do return (tag Result<I32,IoError> Ok 4) end
    when (or (ne ready 1) (or (ne stale -1) (ne left 0))) do return (tag Result<I32,IoError> Ok 5) end
    when (eq mode 2) do return (tag Result<I32,IoError> Ok 0) end
    try mesh:Bytes := (Fs.ReadAll ["mesh.bin" 8388608] [] [])
    try bad:Bytes := (Fs.ReadAll ["bad.bin" 8388608] [] [])
    try valid:Bytes := (Fs.ReadAll ["valid.bin" 8388608] [] [])
    run indexed:I32 := (R.IndexedMeshAsync [3 1] [valid] [])
    run indexHandle:I32 := (R.AwaitLoad [indexed] [] [])
    run indexAgain:I32 := (R.IndexedMesh [3 1] [valid] [])
    when (or (eq indexHandle 0) (ne indexHandle indexAgain)) do return (tag Result<I32,IoError> Ok 11) end
    run wrong:I32 := (R.IndexedMeshAsync [3 1] [bad] [])
    run good:I32 := (R.MeshAsync [1] [mesh] [])
    run failure:I32 := (R.AwaitLoad [wrong] [] [])
    run handle:I32 := (R.AwaitLoad [good] [] [])
    run same:I32 := (R.Mesh [1] [mesh] [])
    when (or (eq wrong 0) (ne failure 0)) do return (tag Result<I32,IoError> Ok 6) end
    when (or (eq handle 0) (ne handle same)) do return (tag Result<I32,IoError> Ok 7) end
    try big:Bytes := (Fs.ReadAll ["big.bin" 8388608] [] [])
    run pending:I32 := (R.BufferAsync [] [big] [])
    run stopped:Bool := (R.CancelLoad [pending] [] [])
    run tail:I32 := (R.BufferAsync [] [big] [])
  give (tag Result<I32,IoError> Ok (if (and stopped (gt tail 0)) 0 8))
end

pub proc Main in [mode:I32] read [] edit [] fx [fs.read console.write] out I32
  do
    run answer:Result<I32,IoError> := (Check [mode] [] [])
  give (match answer [Ok [status] status] [Err [err] -1])
end
"""

class Assets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.folder = Path(temp.name)
        for name, data in [('a', bytes(4)), ('mesh', bytes(40)), ('big', bytes(1048576)),
                           ('valid', bytes(36)+struct.pack('<4i',0,1,2,0)),
                           ('bad', bytes(36)+struct.pack('<4i',0,1,3,0))]:
            (cls.folder/(name+'.bin')).write_bytes(data)
        (cls.folder/'AssetTest.sun').write_bytes(SOURCE.encode())
        (cls.folder/'AsyncResources.sun').write_bytes((ROOT/'examples/AsyncResources.sun').read_bytes())
        for name in ('AssetTest','AsyncResources'):
            sp.run([CLI,'build',name+'.sun',*(['-o'] if WIN else []),name+'.slb'],
                   cwd=cls.folder,check=True,timeout=60)

    def invoke(self, mode, budget='16777216', flags=('--threads','4')):
        args = ['--allow-read','.', 'exec','AssetTest.slb','Main',str(mode)] if mode is not None else [
            'exec','AsyncResources.slb','Main']
        p=sp.run([VM,*flags,'--allow','console.write',*args],cwd=self.folder,timeout=25,
                 capture_output=True,env=dict(os.environ,SUNLESS_RESOURCE_BYTES=budget,SUNLESS_AUDIT='1'))
        self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),p.stderr)
        self.assertIn(b'live_bytes=0',p.stderr)

    def test_mixed_jobs(self):
        for flags in (['--single-thread'],['--threads','2'],['--threads','4']):
            self.invoke(None,flags=flags)

    def test_coalescing_and_cleanup(self):
        for flags in (['--single-thread'],['--threads','4']):
            self.invoke(0,flags=flags)

    def test_capacity(self):
        self.invoke(1,'3')
        self.invoke(2,'4')
        self.invoke(3,'4')

    @unittest.skipUnless(WIN, 'Windows graphics')
    def test_async_drawing(self):
        from m12_2_resources import SOURCE as graphics
        for var, call in [('tex','Texture [1 1] [a]'), ('model','Mesh [1] [b]'), ('uv','Mesh [1] [c]')]:
            before=f'run {var}:I32 := (R.{call} [])'
            self.assertIn(before,graphics)
            async_call=call.replace(' ', 'Async ',1)
            graphics=graphics.replace(before,f'run {var}Req:I32 := (R.{async_call} [])\n'
                                     f'    run {var}:I32 := (R.AwaitLoad [{var}Req] [] [])')
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder)
            (root/'Handles.sun').write_bytes(graphics.encode())
            (root/'a.bin').write_bytes(bytes([255,40,100,255]))
            (root/'b.bin').write_bytes(struct.pack('<10i',-50,-50,100,0,50,100,50,-50,100,255))
            (root/'c.bin').write_bytes(struct.pack('<16i',-50,-50,100,0,0,0,50,100,0,1000,50,-50,100,1000,0,255))
            sp.run([CLI,'build','Handles.sun','-o','draw.slb'],check=True,cwd=root,timeout=60)
            p=sp.run([CLI,'--threads','4','--allow-read','.','--allow','console.write',
                      'exec','draw.slb','Main','3'],cwd=root,capture_output=True,timeout=30)
            self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),p.stderr)

    def test_grant(self):
        p=sp.run([VM,'exec','AsyncResources.slb','Main'],cwd=self.folder,capture_output=True,timeout=20)
        self.assertEqual(p.returncode,5)

if __name__=='__main__':
    unittest.main()
