"""Shared async sprite tickets, priority, cancellation and serial pixel parity."""
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM, WIN

IMAGE = ('SLS1 127 193;clear #15274960;rect 1 4 120 186 #ef883078;'
         'circle 63 96 62 #00b3bc99;line 126 192 3 0 #ffff007f;'
         'line 0 64 126 64 #5020ffbb;pixel 10 128 #ffdd77aa;'
         'pal F #fde08591;template ray F./FF;layer 4 172;stamp ray 8 20 93 164 90 1;'
         'layer 1;row 8 64 F.F.F;stamp ray 0 125 64 66 270 2 0 0 2 2')
SOURCE = """module Waves
use std.console.resources as R
use std.fs as Fs
proc Check in [mode:I32] read [] edit [] fx [fs.read console.write] out Result<I32,IoError>
  do
    let name:Text := "moon.sls"
    let other:Text := "star.sls"
    let source:Text := "IMAGE"
    when (eq mode 4) do
      let broken:Text := "SLS1 2 2;circle 1 1 4 #ffffffff"
      run invalid:I32 := (R.DefineSpriteAsync [] [name broken] [])
      run original:Bool := (R.DefineSprite [] [name source] [])
      run current:I32 := (R.OpenSprite [] [name] [])
      run clone:I32 := (R.DefineSpriteAsync [] [other source] [])
      run second:I32 := (R.AwaitLoad [clone] [] [])
      run total:I32 := (R.UsedBytes [] [] [])
      when (or (ne invalid 0) (or (not original) (ne current second))) do return (tag Result<I32,IoError> Ok 9) end
      when (ne total 98044) do return (tag Result<I32,IoError> Ok 10) end
    end
    when (eq mode 5) do
      run enabled:Bool := (R.StreamBudget [196088 1 500] [] [])
      run job:I32 := (R.DefineSpriteAsync [] [name source] [])
      run warm:Bool := (R.Preload [job 200] [] [])
      for j from 0 until 4 do
        run issued:I32 := (R.StreamStep [] [] [])
        run pc:I32 := (R.LoadProgress [job] [] [])
        when (ne issued 1) do return (tag Result<I32,IoError> Ok 11) end
        when (and (lt j 3) (or (eq pc 0) (eq pc 100))) do return (tag Result<I32,IoError> Ok 12) end
      end
      run activated:I32 := (R.Activate [job] [] [])
      when (eq activated 0) do return (tag Result<I32,IoError> Ok 13) end
    end
    when (eq mode 1) do
      run config:Bool := (R.StreamBudget [196088 1 500] [] [])
      let tiny:Text := "SLS1 1 1"
      run low:I32 := (R.DefineSpriteAsync [] [other tiny] [])
      run high:I32 := (R.DefineSpriteAsync [] [name source] [])
      run before:I32 := (R.UsedBytes [] [] [])
      run p:Bool := (R.Preload [low 1] [] [])
      run q:Bool := (R.Preload [high 255] [] [])
      run step:I32 := (R.StreamStep [] [] [])
      run size:I32 := (R.UsedBytes [] [] [])
      run early:I32 := (R.Activate [high] [] [])
      run visible:I32 := (R.OpenSprite [] [name] [])
      when (or (ne size 98044) (ne before 0)) do return (tag Result<I32,IoError> Ok 1) end
      when (or (ne early 0) (ne visible 0)) do return (tag Result<I32,IoError> Ok 2) end
      run stop:Bool := (R.CancelLoad [low] [] [])
      for i from 0 until 3 do
        run tick:I32 := (R.StreamStep [] [] [])
      end
      run result:I32 := (R.AwaitLoad [high] [] [])
      when (or (not stop) (eq result 0)) do return (tag Result<I32,IoError> Ok 3) end
      run saved:Bool := (R.Release [result] [] [])
    end
    when (eq mode 2) do
      for i from 0 until 40 do
        run ticket:I32 := (R.DefineSpriteAsync [] [name source] [])
        run cancel:Bool := (R.CancelLoad [ticket] [] [])
        run memory:I32 := (R.UsedBytes [] [] [])
        when (or (not cancel) (ne memory 0)) do return (tag Result<I32,IoError> Ok 4) end
      end
      run leftover:I32 := (R.DefineSpriteAsync [] [name source] [])
      return (tag Result<I32,IoError> Ok (if (gt leftover 0) 0 5))
    end
    when (eq mode 3) do
      run rejected:I32 := (R.DefineSpriteAsync [] [name source] [])
      return (tag Result<I32,IoError> Ok rejected)
    end
    when (eq mode 0) do
      run a:I32 := (R.DefineSpriteAsync [] [name source] [])
      run b:I32 := (R.OpenSpriteAsync [] [name] [])
      run c:I32 := (R.OpenSpriteAsync [] [name] [])
      run dupe:I32 := (R.DefineSpriteAsync [] [name source] [])
      run conflict:Bool := (R.DefineSprite [] [name source] [])
      run cancelled:Bool := (R.CancelLoad [a] [] [])
      when (or conflict (or (ne dupe 0) (not cancelled))) do return (tag Result<I32,IoError> Ok 6) end
      run h:I32 := (R.AwaitLoad [b] [] [])
      run same:I32 := (R.Activate [c] [] [])
      run stale:I32 := (R.LoadStatus [c] [] [])
      when (or (ne h same) (or (eq h 0) (ne stale -1))) do return (tag Result<I32,IoError> Ok 7) end
      run once:Bool := (R.Release [h] [] [])
      run twice:Bool := (R.Release [same] [] [])
    end
    try pixels:Bytes := (Fs.ReadAll ["ref.bin" 100000] [] [])
    run fresh:I32 := (R.OpenSpriteAsync [] [name] [])
    run handle:I32 := (R.Activate [fresh] [] [])
    run raw:I32 := (R.Texture [127 193] [pixels] [])
    run used:I32 := (R.UsedBytes [] [] [])
  give (tag Result<I32,IoError> Ok (if (and (gt handle 0) (and (eq handle raw) (eq used 98044))) 0 8))
end
pub proc Main in [mode:I32] read [] edit [] fx [fs.read console.write] out I32
  do
    run answer:Result<I32,IoError> := (Check [mode] [] [])
  give (match answer [Ok [status] status] [Err [err] -1])
end
""".replace('IMAGE', IMAGE)


class Stream(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = folder = Path(tmp.name)
        (folder/'Waves.sun').write_bytes(SOURCE.encode())
        (folder/'ref.sls').write_bytes(IMAGE.encode())
        (folder/'ref.bin').write_bytes(sp.check_output([CLI, 'sls-rgba', 'ref.sls'], cwd=folder))
        sp.run([CLI, 'build', 'Waves.sun', *(['-o'] if WIN else []), 'Waves.slb'],
               cwd=folder, check=True, timeout=90)

    def verify(self, mode):
        for n in ((1,) if mode == 5 else (1, 2, 4, 8)):
            with self.subTest(threads=n):
                p = sp.run([VM, '--threads', str(n), '--allow-read', '.', '--allow', 'console.write',
                            'exec', 'Waves.slb', 'Main', str(mode)], cwd=self.folder,
                           capture_output=True, timeout=40, env=dict(os.environ, SUNLESS_AUDIT='1',
                           SUNLESS_RESOURCE_BYTES='98043' if mode == 3 else '196088'))
                self.assertEqual((p.returncode, p.stdout.strip()), (0, b'0'), p.stderr)
                self.assertIn(b'live_bytes=0', p.stderr)

    def test_shared(self): self.verify(0)
    def test_stream(self): self.verify(1)
    def test_cleanup(self): self.verify(2)
    def test_budget(self): self.verify(3)
    def test_dedup(self): self.verify(4)
    def test_steps(self): self.verify(5)


if __name__ == '__main__':
    unittest.main()
