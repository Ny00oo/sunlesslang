"""SLS1 frame packing, timing, metadata isolation and streaming."""
import hashlib
import json
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM, WIN


class Atlas(unittest.TestCase):
    def invoke(self, data, check=False, bad=False):
        with tempfile.TemporaryDirectory() as tmp:
            file = Path(tmp)/'frames.sls'
            file.write_bytes(data.encode())
            p = sp.run([CLI, 'sls-check' if check else 'sls-rgba', file],
                       capture_output=True, timeout=20)
            if bad:
                self.assertEqual((p.returncode, p.stdout), (1, b''))
                self.assertIn(b'SLS1 byte', p.stderr)
            else:
                self.assertEqual(p.returncode, 0, p.stderr)
                return json.loads(p.stdout) if check else p.stdout

    def test_cells(self):
        src = ('SLS1 2 2;pal R #ff0000ff;frame 10 0 0;layer 2;pixel 0 0 R;'
               'frame 30 1 1;clear #00ff00ff;frame 60 2 2;row 0 1 RR')
        z, r, g = bytes(4), bytes.fromhex('ff0000ff'), bytes.fromhex('00ff00ff')
        self.assertEqual(self.invoke(src), r+z+g+g+z+z+g+g+z*4+r+r+z*2)
        meta = self.invoke(src, True)
        self.assertEqual((meta['width'], meta['height'], meta['duration'], meta['loop']), (4,4,100,1))
        self.assertEqual(meta['frames'][2], dict(ms=60,x=2,y=2))

    def test_invalid(self):
        for bad in ['loop 1', 'loop 2;frame 1 0 0', 'loop 0;loop 1;frame 1 0 0',
                    'frame 0 0 0','frame 60001 0 0','frame 1 3 0','frame 1 -1 0',
                    'frame 1 0','frame 1 0 0 0','frame 1 0 0;loop 1',
                    'clear #00000000;frame 1 0 0','frame 1 0 0;pixel 2 0 #ffffffff',
                    'frame 1 0 0;'*129]:
            with self.subTest(bad=bad):
                self.invoke('SLS1 2 2;'+bad, bad=True)
        self.invoke('SLS1 513 513;frame 1 0 0;frame 1 0 0', bad=True)

    def test_limits(self):
        meta = self.invoke('SLS1 128 64;'+'frame 60000 128 64;'*128, True)
        self.assertEqual((meta['duration'],meta['bytes']), (7680000,4194304))
        self.assertNotIn('frames', self.invoke('SLS1 1 1', True))

    def test_demo(self):
        data = (ROOT/'examples/Ember.sls').read_text()
        self.assertIn(';'.join(data.splitlines()), (ROOT/'examples/AtlasFlight.sun').read_text())
        self.assertEqual(hashlib.sha256(self.invoke(data)).hexdigest(),
                         'b2e0d5efabf7da508906de69fc24556146ecd1f3e76262b8cd090cd8f3eb8df4')

    def test_vm(self):
        data = ';'.join((ROOT/'examples/Ember.sls').read_text().splitlines())
        other = data.replace('loop 1','loop 0').replace('frame 120 20 20','frame 20 4 5')
        lines = ['module ClipTest','use std.console.resources as R',
                 'pub proc Main in [] read [] edit [] fx [console.write] out I32','  do',
                 '    let a:Text := "one.sls"', '    let b:Text := "two.sls"',
                 f'    let source:Text := "{data}"',f'    let second:Text := "{other}"',
                 '    run budget:Bool := (R.StreamBudget [51200 1 500] [] [])',
                 '    run job:I32 := (R.DefineSpriteAsync [] [a source] [])',
                 '    run before:I32 := (R.FrameCount [] [a] [])',
                 '    run queued:Bool := (R.Preload [job 200] [] [])',
                 '    run tick:I32 := (R.StreamStep [] [] [])',
                 '    run first:I32 := (R.AwaitLoad [job] [] [])',
                 '    run defined:Bool := (R.DefineSprite [] [b second] [])',
                 '    run same:I32 := (R.OpenSprite [] [b] [])',
                 '    when (or (ne before 0) (or (eq first 0) (ne first same))) do return 1 end']
        checks = [('FrameCount [] [a]',4),('UsedBytes [] []',25600),
                  ('FrameAt [-1] [a]',-1),('FrameAt [0] [a]',0),('FrameAt [119] [a]',0),
                  ('FrameAt [120] [a]',1),('FrameAt [200] [a]',2),('FrameAt [330] [a]',3),
                  ('FrameAt [410] [a]',0),('FrameAt [410] [b]',3),('FrameAt [20] [b]',1),
                  ('FrameInfo [0 1] [b]',4),('FrameInfo [0 2] [b]',5),
                  ('FrameInfo [4 0] [a]',-1),('FrameInfo [0 9] [a]',-1)]
        checks += [(f'FrameInfo [3 {i}] [a]',v) for i,v in enumerate([80,20,20,40,40,40,40,410,1])]
        for j,(op,value) in enumerate(checks,2):
            lines.extend([f'    run v{j}:I32 := (R.{op} [])',
                          f'    when (ne v{j} {value}) do return {j} end'])
        lines.extend(['    run done:Bool := (R.Release [first] [] [])',
                      '    run closed:Bool := (R.Release [same] [] [])',
                      '  give (if (and done closed) 0 99)','end'])
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp)/'ClipTest.sun').write_bytes(('\n'.join(lines)+'\n').encode())
            sp.run([CLI,'build','ClipTest.sun',*(['-o'] if WIN else []),'ClipTest.slb'],
                   cwd=tmp,timeout=90,check=True)
            for n in (1,2,4,8):
                p=sp.run([VM,'--threads',str(n),'--allow','console.write','exec','ClipTest.slb','Main'],
                         cwd=tmp,env=dict(os.environ,SUNLESS_AUDIT='1'),timeout=30,capture_output=True)
                self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),p.stderr)
                self.assertIn(b'live_bytes=0',p.stderr)


if __name__ == '__main__':
    unittest.main()
