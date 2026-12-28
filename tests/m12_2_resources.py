"""Exercise the SLB resource API through both packers and the actual VM."""
import os
from pathlib import Path
import struct
import subprocess as sp
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
WIN = os.name == 'nt'
CLI = ROOT / ('sunless.exe' if WIN else 'sunless')
VM = ROOT / ('sunless-vm.exe' if WIN else 'sunless-vm')
SOURCE = """module Handles
use std.console.resources as R
use std.console.gfx as G
use std.console.draw as D
use std.fs as Fs

proc Load in [mode:I32] read [] edit [] fx [fs.read console.write] out Result<I32,IoError>
  do
    try a:Bytes := (Fs.ReadAll ["a.bin" 8388608] [] [])
    try b:Bytes := (Fs.ReadAll ["b.bin" 8388608] [] [])
    try c:Bytes := (Fs.ReadAll ["c.bin" 8388608] [] [])
    run tex:I32 := (R.Texture [1 1] [a] [])
    run model:I32 := (R.Mesh [1] [b] [])
    run used:I32 := (R.UsedBytes [] [] [])
    run limit:I32 := (R.LimitBytes [] [] [])
    when (eq mode 1) do return (tag Result<I32,IoError> Ok used) end
    when (eq mode 2) do return (tag Result<I32,IoError> Ok limit) end
    when (eq mode 3) do
      run first:I32 := (G.Frame [] [] [])
      run camera:Unit := (D.Begin3D [600 400 70 0 0 0 0 0] [] [])
      run sprite:Bool := (R.Sprite [tex 0 0 12 12] [] [])
      run face:Bool := (R.DrawMesh [model 0 0 0 0] [] [])
      run uv:I32 := (R.Mesh [1] [c] [])
      run painted:Bool := (R.DrawMesh [uv tex 0 0 1] [] [])
      run wrong:Bool := (R.DrawMesh [uv model 0 0 0] [] [])
      run overflow:Bool := (R.DrawMesh [model 0 2147483647 0 0] [] [])
      run swapped:Bool := (R.Sprite [model 0 0 12 12] [] [])
      var commands:List<I32> := (list<I32>)
      set commands := (append (append (append (append (append (take commands) model) 0) 100) 0) 0)
      run short:Bool := (R.DrawBatch [2] [commands] [])
      set commands := (append (append (append (append (append (take commands) uv) tex) 1000) 0) 0)
      run batch:Bool := (R.DrawBatch [2] [commands] [])
      run invalidCount:Bool := (R.DrawBatch [1025] [commands] [])
      when (or short (or invalidCount (not batch))) do return (tag Result<I32,IoError> Ok 5) end
      run shown:I32 := (G.Frame [] [] [])
      return (tag Result<I32,IoError> Ok (if (and (and sprite face) (and painted (not (or swapped (or wrong overflow))))) 0 1))
    end
    run again:I32 := (R.Texture [1 1] [a] [])
    try copy:Bytes := (Fs.ReadAll ["a.bin" 4] [] [])
    run same:I32 := (R.Texture [1 1] [copy] [])
    run second:I32 := (R.Mesh [1] [b] [])
    run invalid:I32 := (R.Mesh [2] [b] [])
    run bad:I32 := (R.Texture [2147483647 2] [a] [])
    run size:I32 := (R.UsedBytes [] [] [])
    when (or (ne size 44) (or (ne invalid 0) (ne bad 0))) do return (tag Result<I32,IoError> Ok 1) end
    when (or (ne tex same) (or (ne tex again) (ne second model))) do return (tag Result<I32,IoError> Ok 2) end
    run one:Bool := (R.Release [again] [] [])
    run two:Bool := (R.Release [same] [] [])
    run left:I32 := (R.UsedBytes [] [] [])
    run three:Bool := (R.Release [tex] [] [])
    run stale:Bool := (R.Release [tex] [] [])
    run four:Bool := (R.Release [model] [] [])
    run five:Bool := (R.Release [second] [] [])
    run empty:I32 := (R.UsedBytes [] [] [])
    run fresh:I32 := (R.Texture [1 1] [a] [])
    run old:Bool := (R.Release [tex] [] [])
    when (or (or old stale) (or (eq fresh tex) (eq fresh 0))) do return (tag Result<I32,IoError> Ok 3) end
    when (or (ne left 44) (ne empty 0)) do return (tag Result<I32,IoError> Ok 4) end
  give (tag Result<I32,IoError> Ok 0)
end

proc Pixels in [parts:List<U64>] read [] edit [] fx [] out Result<Bytes,IoError>
  do
  give (match (toBytes parts) [Some [v] (tag Result<Bytes,IoError> Ok (take v))] [None [] (tag Result<Bytes,IoError> Err (make IoError [code := 1]))])
end

proc Fill in [] read [] edit [] fx [console.write] out Result<I32,IoError>
  do
    for i from 0 until 257 do
      var parts:List<U64> := (list<U64>)
      for j from 0 until 257 do
        set parts := (append (take parts) (if (eq j i) 1 0))
        set parts := (append (take parts) 0)
        set parts := (append (take parts) 0)
        set parts := (append (take parts) 255)
      end
      try buf:Bytes := (Pixels [(take parts)] [] [])
      run key:I32 := (R.Texture [257 1] [buf] [])
      when (ne (gt key 0) (lt i 256)) do return (tag Result<I32,IoError> Ok 1) end
    end
  give (tag Result<I32,IoError> Ok 0)
end

pub proc Slots in [] read [] edit [] fx [console.write] out I32
  do
    run answer:Result<I32,IoError> := (Fill [] [] [])
  give (match answer [Ok [status] status] [Err [err] -1])
end

pub proc Main in [mode:I32] read [] edit [] fx [fs.read console.write] out I32
  do
    run answer:Result<I32,IoError> := (Load [mode] [] [])
  give (match answer [Ok [status] status] [Err [err] -1])
end
"""


class Resources(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        (ROOT / '.tmp').mkdir(exist_ok=True)
        tmp = tempfile.TemporaryDirectory(dir=ROOT/'.tmp')
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        (cls.folder/'Handles.sun').write_bytes(SOURCE.encode())
        (cls.folder/'a.bin').write_bytes(bytes([255, 40, 100, 255]))
        (cls.folder/'b.bin').write_bytes(struct.pack('<10i', -50,-50,100, 0,50,100, 50,-50,100, 0xff0000))
        (cls.folder/'c.bin').write_bytes(struct.pack('<16i', -50,-50,100,0,0, 0,50,100,0,1000, 50,-50,100,1000,0, 0xffffff))
        sp.run([CLI, 'build', 'Handles.sun', *(['-o'] if WIN else []), 'app.slb'],
               cwd=cls.folder, check=True, timeout=100)

    def call(self, mode, budget='16777216', flags=(), status=0, grant=True, host=VM):
        env = dict(os.environ, SUNLESS_RESOURCE_BYTES=budget, SUNLESS_AUDIT='1')
        args = [host, *flags, '--allow-read', '.']
        if grant:
            args += ['--allow', 'console.write']
        p = sp.run([*args, 'exec', 'app.slb', 'Main', str(mode)], cwd=self.folder,
                   env=env, capture_output=True, timeout=30)
        self.assertEqual(p.returncode, status, p.stderr[-500:])
        if status != 5:
            self.assertIn(b'live_bytes=0', p.stderr)
        return p.stdout.strip() if not status else p.stderr

    def test_packers(self):
        sp.run([sys.executable, ROOT/'tools/sunlessc.py', '--vm', VM, 'Handles.sun', 'guest.slb'],
               cwd=self.folder, check=True, timeout=180)
        self.assertEqual((self.folder/'app.slb').read_bytes(), (self.folder/'guest.slb').read_bytes())

    def test_slots(self):
        env = dict(os.environ, SUNLESS_AUDIT='1', SUNLESS_RESOURCE_BYTES='16777216')
        p = sp.run([VM, '--steps', '10000000', '--allow', 'console.write', 'exec', 'app.slb', 'Slots'],
                   env=env, cwd=self.folder, capture_output=True, timeout=100)
        self.assertEqual(p.returncode, 0, p.stderr[-500:])
        self.assertEqual(p.stdout.strip(), b'0')
        self.assertIn(b'live_bytes=0', p.stderr)

    def test_cancel(self):
        host = ROOT / ('vm-slices.exe' if WIN else 'vm-slices')
        p = sp.run([host, 'app.slb', '--resources'], cwd=self.folder, capture_output=True,
                   env=dict(os.environ, SUNLESS_AUDIT='1', SUNLESS_RESOURCE_BYTES='44'), timeout=30)
        self.assertEqual(p.returncode, 0, p.stderr[-500:])
        self.assertEqual(p.stdout.strip(), b'0')
        self.assertEqual(p.stderr.count(b'live_bytes=0'), 2)

    def test_geometry(self):
        host = ROOT / ('vm-slices.exe' if WIN else 'vm-slices')
        p = sp.run([host, 'app.slb', '--geometry'], cwd=self.folder, capture_output=True,
                   env=dict(os.environ, SUNLESS_RESOURCE_BYTES='16777216'), timeout=60)
        self.assertEqual(p.returncode, 0, p.stderr[-500:])
        self.assertIn(b'Geometry OK', p.stdout)

    def test_indexed_example(self):
        demo = ROOT / 'docs/roadmap/Batch.sun'
        (self.folder/'Batch.sun').write_bytes(demo.read_bytes())
        sp.run([CLI, '--require-api', '1.2.0', 'build', 'Batch.sun',
                *(['-o'] if WIN else []), 'batch.slb'], cwd=self.folder, check=True, timeout=100)
        sp.run([VM, 'verify', 'batch.slb'], cwd=self.folder, check=True, timeout=20)
        if WIN:
            result = sp.run([CLI, '--allow', 'console.write', 'exec', 'batch.slb', 'Main'],
                            env=dict(os.environ, SUNLESS_RESOURCE_BYTES='128', SUNLESS_AUDIT='1'),
                            cwd=self.folder, capture_output=True, timeout=40)
            self.assertEqual(result.returncode, 0, result.stderr[-500:])
            self.assertEqual(result.stdout.strip(), b'0')
            self.assertIn(b'live_bytes=0', result.stderr)

    def test_handles(self):
        self.assertEqual(self.call(0, '44'), b'0')
        self.assertEqual(self.call(0, host=CLI), b'0')

    def test_limits(self):
        for limit, used in [('0',0), ('bad',0), ('3',0), ('4',4), ('43',4), ('44',44)]:
            self.assertEqual(self.call(1, limit), str(used).encode())
        self.assertEqual(self.call(2, flags=('--heap-mib','1')), b'1048576')

    def test_denial_and_abort(self):
        self.assertIn(b'SL-F002', self.call(0, grant=False, status=5))
        self.assertIn(b'SL-R009', self.call(0, flags=('--native-calls','5'), status=4))

    @unittest.skipUnless(WIN, 'Windows graphics')
    def test_graphics(self):
        self.assertEqual(self.call(3, host=CLI), b'0')


if __name__ == '__main__':
    unittest.main(verbosity=2)
