"""Black-box VM checks for composite actors without a window or file grants."""
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM, WIN


class Composite(unittest.TestCase):
    def setUp(self):
        self.code = ['module ActorTest', 'use std.console.resources as R',
                     'pub proc Main in [] read [] edit [] fx [console.write] out I32', '  do']

    def run_op(self, call, expected, typ='I32'):
        n = len(self.code)
        self.code.append(f'    run v{n}:{typ} := (R.{call})')
        if typ == 'Bool':
            fail = f'(not v{n})' if expected else f'v{n}'
        else:
            fail = f'(ne v{n} {expected})'
        self.code.append(f'    when {fail} do return {n} end')

    def sprite(self, name, data):
        self.code.extend([f'    let {name}:Text := "{name}.sls"',
                          f'    let {name}Data:Text := "{data}"'])
        self.run_op(f'DefineSprite [] [{name} {name}Data] []', True, 'Bool')

    def create(self):
        self.code.extend(['    run actor:I32 := (R.Composite [4 4] [] [])',
                          '    when (eq actor 0) do return 1 end'])

    def part(self, slot, name, args='0 0 0 2 2 0 0 0', valid=True):
        self.run_op(f'SetPart [actor {slot} {args}] [{name}] []', valid, 'Bool')

    def pixel(self, x, y, channel, value):
        self.run_op(f'CompositePixel [actor {x} {y} {channel}] [] []', value)

    def verify(self, budget=16777216):
        with tempfile.TemporaryDirectory() as tmp:
            src = '\n'.join(self.code+['  give 0','end',''])
            (Path(tmp)/'ActorTest.sun').write_bytes(src.encode())
            sp.run([CLI,'build','ActorTest.sun',*(['-o'] if WIN else []),'ActorTest.slb'],
                   cwd=tmp,timeout=90,check=True)
            for n in (1,4):
                p=sp.run([VM,'--threads',str(n),'--allow','console.write','exec','ActorTest.slb','Main'],
                         cwd=tmp,env=dict(os.environ,SUNLESS_RESOURCE_BYTES=str(budget),SUNLESS_AUDIT='1'),
                         timeout=30,capture_output=True)
                self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),p.stderr)
                self.assertIn(b'live_bytes=0',p.stderr)

    def test_swap_order_and_alpha(self):
        self.sprite('red','SLS1 1 1;clear #ff0000ff')
        self.sprite('blue','SLS1 1 1;clear #0000ff80')
        self.create()
        self.pixel(0,0,3,0)
        self.part(31,'blue')
        self.part(0,'red')
        self.pixel(0,0,0,127)
        self.pixel(1,1,2,128)
        self.part(0,'red','0 0 0 2 2 1 0 0')
        self.pixel(0,0,0,255)
        self.part(0,'blue')
        self.pixel(0,0,3,192)
        self.run_op('RemovePart [actor 0] [] []',True,'Bool')
        self.run_op('RemovePart [actor 0] [] []',False,'Bool')
        self.pixel(0,0,3,128)
        self.verify()

    def test_transform_clip(self):
        self.sprite('arm','SLS1 2 1;pixel 0 0 #ff0000ff;pixel 1 0 #00ff00ff')
        self.create()
        self.part(3,'arm','0 1 0 1 4 2 90 0')
        self.pixel(1,1,0,255)
        self.pixel(1,2,1,255)
        self.part(3,'arm','0 -1 0 4 1 2 0 1')
        self.pixel(0,0,1,255)
        self.pixel(1,0,0,255)
        self.pixel(1,2,3,0)
        self.part(3,'arm','0 2147483647 -200 2 1 2 0 0')
        self.pixel(0,0,3,0)
        self.verify()

    def test_atlas(self):
        self.sprite('head','SLS1 2 1;frame 20 1 1;clear #ff0000ff;frame 30 0 0;clear #00ff00ff')
        self.create()
        self.part(2,'head','0 2 2 2 1 1 0 0')
        self.pixel(1,1,0,255)
        self.run_op('PartFrame [actor 2 1] [] []',True,'Bool')
        self.pixel(1,1,3,0)
        self.pixel(2,2,1,255)
        self.run_op('PartFrame [actor 2 2] [] []',False,'Bool')
        self.pixel(2,2,1,255)
        self.verify()

    def test_invalid_is_atomic(self):
        self.sprite('body','SLS1 1 1;clear #ff0000ff')
        self.code.append('    let unknown:Text := "missing.sls"')
        self.create()
        self.part(0,'body')
        self.part(0,'unknown',valid=False)
        self.part(32,'body',valid=False)
        for args in ('1 0 0 2 2 0 0 0','0 0 0 2 2 0 45 0','0 0 0 0 2 0 0 0','0 0 0 2 2 0 0 4'):
            self.part(0,'body',args,False)
        self.pixel(0,0,0,255)
        self.pixel(4,0,0,-1)
        self.pixel(0,0,4,-1)
        self.verify()

    def test_independent_actors(self):
        self.sprite('shared','SLS1 1 1;clear #204080ff')
        self.create()
        self.code.append('    run second:I32 := (R.Composite [4 4] [] [])')
        self.part(0,'shared')
        self.run_op('CompositePixel [second 0 0 3] [] []',0)
        self.run_op('SetPart [second 31 0 1 1 1 1 4 270 3] [shared] []',True,'Bool')
        self.run_op('Release [actor] [] []',True,'Bool')
        self.run_op('CompositePixel [second 1 1 2] [] []',128)
        self.run_op('Release [second] [] []',True,'Bool')
        self.run_op('UsedBytes [] [] []',4)
        self.verify()

    def test_lifetime(self):
        self.run_op('StreamBudget [65536 1 100] [] []',True,'Bool')
        self.create()
        self.run_op('Release [actor] [] []',True,'Bool')
        self.run_op('UsedBytes [] [] []',0)
        self.pixel(0,0,0,-1)
        self.run_op('Release [actor] [] []',False,'Bool')
        self.run_op('Composite [1025 1] [] []',0)
        self.run_op('Composite [128 128] [] []',0)
        self.verify(65536)


if __name__ == '__main__':
    unittest.main()
