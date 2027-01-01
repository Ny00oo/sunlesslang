"""Run one-file guest programs on the real worker pool."""
from collections import deque
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM, WIN

DEMO=(ROOT/'examples/ParallelNavigation.sun').read_text(encoding='utf-8')
PREFIX=DEMO.split('    var changed')[0]
SUFFIX='  give (tag Result<I32,IoError> Ok 0)\nend\n\n'+DEMO[DEMO.index('pub proc Main'):]


def bfs(cells,start,goal):
    if cells[start] or cells[goal]: return -2,0
    q=deque([(start,1)])
    seen={start}
    while q:
        pos,n=q.popleft()
        if pos==goal: return 1,n
        for other in range(len(cells)):
            if other in seen or cells[other]: continue
            if abs(pos//8-other//8)+abs(pos%8-other%8)==1:
                q.append((other,n+1))
                seen.add(other)
    return 2,0


def decisions():
    cells=[int(i%8==4 or i in (9,10,11,25,41)) for i in range(64)]
    rows=[(0,59,20,-1),(0,63,20,-1),(0,4,20,-1),(63,0,2,47),
          (17,62,1,-1),(9,18,8,-1),(59,0,20,-1),(32,32,0,-1)]
    s=PREFIX+'    var agents:List<I32> := (list<I32>)\n'
    for x in cells: s+=f'    set parts := (append (take parts) {x})\n'
    for row in rows:
        for x in row: s+=f'    set agents := (append (take agents) {x})\n'
    s+="""
    try cells:Bytes := (Pixels [(take parts)] [] [])
    run world:I32 := (N.Snapshot [8 8 1] [cells] [])
    run ticket:I32 := (N.Plan [world] [agents] [])
    run tile:I32 := (N.Cell [world 4] [] [])
    run outside:I32 := (N.Cell [world 64] [] [])
    when (or (ne tile 1) (ne outside -1)) do return (tag Result<I32,IoError> Ok 91) end
    """
    for i,(start,target,radius,patrol) in enumerate(rows):
        chase=abs(start//8-target//8)+abs(start%8-target%8)<=radius
        goal=target if chase else patrol if patrol>=0 else start
        decision=1 if chase else 2 if patrol>=0 else 0
        status,length=bfs(cells,start,goal)
        for fn,expected in [('Await',status),('Status',status),('Decision',decision),('Length',length)]:
            s+=f'\n    run check{fn}{i}:I32 := (N.{fn} [ticket {i}] [] [])\n'
            s+=f'    when (ne check{fn}{i} {expected}) do return (tag Result<I32,IoError> Ok {i+1}) end\n'
    return s+SUFFIX


STRESS=PREFIX+"""
    var agents:List<I32> := (list<I32>)
    for i from 0 until 1024 do
      set parts := (append (take parts) (if (eq (rem i 32) 16) 1 0))
    end
    for j from 0 until 128 do
      set agents := (append (append (take agents) 0) 1023)
      set agents := (append (append (take agents) 99) -1)
    end
    try cells:Bytes := (Pixels [(take parts)] [] [])
    run wrong:I32 := (N.Snapshot [31 32 1] [cells] [])
    run world:I32 := (N.Snapshot [32 32 1] [cells] [])
    run ticket:I32 := (N.Plan [world] [agents] [])
    run excess:I32 := (N.PathAsync [world 1 2] [] [])
    run stopped:Bool := (N.Cancel [ticket] [] [])
    run again:Bool := (N.Cancel [ticket] [] [])
    run cancelled:I32 := (N.Status [ticket 127] [] [])
    run freed:Bool := (N.Release [ticket] [] [])
    run stale:I32 := (N.Status [ticket 0] [] [])
    when (or (ne wrong 0) (or (eq ticket 0) (ne excess 0))) do return (tag Result<I32,IoError> Ok 1) end
    when (or again (not (and stopped freed))) do return (tag Result<I32,IoError> Ok 2) end
    when (or (ne cancelled -3) (ne stale -1)) do return (tag Result<I32,IoError> Ok 3) end
    set agents := (append (take agents) 1)
    run invalid:I32 := (N.Plan [world] [agents] [])
    run finalJob:I32 := (N.PathAsync [world 0 1023] [] [])
    run closed:Bool := (N.Release [world] [] [])
    run gone:I32 := (N.Cell [world 1] [] [])
    when (or (ne invalid 0) (or (eq finalJob 0) (ne gone -1))) do return (tag Result<I32,IoError> Ok 4) end
"""+SUFFIX


class Navigation(unittest.TestCase):
    def check_program(self,src):
        with tempfile.TemporaryDirectory() as folder:
            Path(folder,'ParallelNavigation.sun').write_text(src,encoding='utf-8')
            sp.run([CLI,'build','ParallelNavigation.sun',*(['-o'] if WIN else []),'test.slb'],
                   cwd=folder,check=True,timeout=60)
            for n in (1,2,4):
                mode=['--single-thread'] if n==1 else ['--threads',str(n)]
                p=sp.run([VM,*mode,'--allow','console.write','exec','test.slb','Main'],
                         cwd=folder,capture_output=True,env=dict(os.environ,SUNLESS_AUDIT='1'),timeout=30)
                self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),(n,p.stderr))
                self.assertIn(b'live_bytes=0',p.stderr)
            denied=sp.run([VM,'exec','test.slb','Main'],cwd=folder,capture_output=True,timeout=15)
            self.assertEqual(denied.returncode,5)

    def test_decisions_and_bfs(self): self.check_program(decisions())
    def test_world_change(self): self.check_program(DEMO)
    def test_limits_and_cancel(self): self.check_program(STRESS)

if __name__=='__main__':
    unittest.main()
