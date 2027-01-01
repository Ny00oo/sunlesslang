"""Run one-file guest programs on the real worker pool."""
import shutil
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM, WIN

DEMO=(ROOT/'examples/ParallelMotion.sun').read_text(encoding='utf-8')
PREFIX=DEMO.split('    for i')[0]
REFERENCE=DEMO.split('    for j')[0].replace('use std.console.motion as M','use std.console.motion as M\nuse Effects as E\nuse Animation as A')+"""
    for j from 0 until 96 do
      let mode:I32 := (rem j 3)
      var p:A.Player := (with (A.Start 12 mode) [phase := 10])
      run ok:Bool := (A.Advance [4] [] [p])
      run tick:I32 := (M.Track [j 1] [] [])
      when (or (not ok) (ne tick (A.Tick p))) do return 5 end
      let b:E.Burst := (with (E.New j 50 mode (sub j 60) 32 24) [age := 4])
      let spark:E.Spark := (E.Sample b (rem j 32))
"""
for k,field in enumerate(('x','y','tx','ty','radius','light')):
    REFERENCE+=f"""      run v{k}:I32 := (M.Spark [j (rem j 32) {k}] [] [])
      when (ne v{k} (get spark {field})) do return {k+10} end
"""
REFERENCE+='    end\n  give 0\nend\n'


def edges():
    src=PREFIX
    for name,row in [('tracks',[1,2,1,0,2,-1,1, 8,0,4,1,4,20,-20]),
                     ('bursts',[1,2,1,0,32,1,0, 0,0,0,0,1,1,1])]:
        for x in row: src+=f'    set {name} := (append (take {name}) {x})\n'
    checks=[('Step [2147483647] [tracks bursts]',4),('Track [0 4] []',2147483647),
            ('Track [0 0] []',0),('Track [1 1] []',4),('Track [1 2] []',2),
            ('Track [1 3] []',0),('Burst [0 2] []',1),('Burst [1 2] []',0),
            ('Burst [0 1] []',0),('Spark [0 0 0] []','(sub -2147483647 1)'),
            ('Step [-1] [tracks bursts]',-1)]
    for i,(op,expected) in enumerate(checks):
        src+=f"""    run r{i}:I32 := (M.{op} [])
    when (ne r{i} {expected}) do return {i+1} end
"""
    return src+"""
    set tracks := (append (take tracks) 0)
    run invalid:I32 := (M.Step [1] [tracks bursts] [])
    run prior:I32 := (M.Track [1 1] [] [])
    when (or (ne invalid -1) (ne prior 4)) do return 20 end
    run freeSlot:Bool := (M.Clear [] [] [])
    run stale:I32 := (M.Track [0 1] [] [])
  give (if (and freeSlot (eq stale (sub -2147483647 1))) 0 21)
end
"""


class Motion(unittest.TestCase):
    def check_program(self,src):
        with tempfile.TemporaryDirectory() as folder:
            for name in ('Animation.sun','Effects.sun'):
                shutil.copyfile(ROOT/'examples/engine/src'/name,Path(folder,name))
            Path(folder,'ParallelMotion.sun').write_text(src,encoding='utf-8')
            sp.run([CLI,'build','ParallelMotion.sun',*(['-o'] if WIN else []),'test.slb'],
                   cwd=folder,check=True,timeout=60)
            for n in (1,2,4):
                mode=['--single-thread'] if n==1 else ['--threads',str(n)]
                p=sp.run([VM,*mode,'--allow','console.write','exec','test.slb','Main'],
                         cwd=folder,capture_output=True,env=dict(os.environ,SUNLESS_AUDIT='1'),timeout=30)
                self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),(n,p.stderr))
                self.assertIn(b'live_bytes=0',p.stderr)
            denied=sp.run([VM,'exec','test.slb','Main'],cwd=folder,capture_output=True,timeout=15)
            self.assertEqual(denied.returncode,5)

    def test_reference(self): self.check_program(REFERENCE)
    def test_demo(self): self.check_program(DEMO)
    def test_edges(self): self.check_program(edges())

if __name__=='__main__':
    unittest.main()
