"""M5.7 bounded history compared with an unbounded six-to-102-frame reference."""
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from replay import APP, DEMO, ROOT, compare, reference, regress

MAX=2**64-1
EXTRA="""
pub proc LimitTest
  in [kind:I32 frame:U64] read [] edit [] fx [] out Bool
  do
    let tape:R.Tape := (Inputs 1 0.5 0 1.0 2 0.5)
    run demo:R.Recording := (RecordDemo [tape] [] [])
    run base:H.Window := (H.Start [(get demo initial) tape tape] [] [])
    var win:H.Window := base
    when (eq kind 1) do
      set win := (with win [last := 18446744073709551612])
      run added:I32 := (H.Push [tape] [] [win])
      when (or (ne added 0) (ne (get win last) 18446744073709551615)) do return false end
      let previous:H.Window := win
      run denied:I32 := (H.Push [tape] [] [win])
      when (or (ne denied -4) (ne previous win)) do return false end
      run changed:I32 := (H.Revise [frame (Command 1 0.5)] [] [win])
      return (and (eq changed 0) (eq (H.Locate frame win) 6))
    end
    when (eq kind 2) do set win := (with win [last := 5]) end
    when (eq kind 3) do set win := (with win [last := 0]) end
    when (eq kind 4) do
      let pair:R.Chain := (get win chain)
      set win := (with win [chain := (with pair [right := (get pair left)])])
    end
    let before:H.Window := win
    var target:C.Scene := (get demo initial)
    run restore:I32 := (H.Restore [frame win] [] [target])
    run revise:I32 := (H.Revise [frame (Command 1 1.0)] [] [win])
    let expected:I32 := (if (eq kind 0) (if (eq frame 0) -1 -2) -3)
    when (or (ne restore expected) (ne revise expected)) do return false end
    when (ne kind 0) do
      run push:I32 := (H.Push [tape] [] [win])
      when (ne push -3) do return false end
    end
  give (and (eq win before) (eq target (get demo initial)))
end

pub proc Carry
  in [] read [] edit [] fx [] out C.Scene
  do
    let a:R.Tape := (Inputs 1 0.5 0 1.0 2 0.5)
    let b:R.Tape := (Inputs 3 1.0 1 0.5 2 0.25)
    run demo:R.Recording := (RecordDemo [a] [] [])
    run start:H.Window := (H.Start [(get demo initial) a a] [] [])
    var win:H.Window := start
    run changed:I32 := (H.Revise [2 (Command 2 0.5)] [] [win])
    run one:I32 := (H.Push [b] [] [win])
    run two:I32 := (H.Push [a] [] [win])
    var scene:C.Scene := (C.Empty)
    run ok:I32 := (H.Restore [12 win] [] [scene])
  give scene
end
"""

TAPE=[1,0.5,0,1,2,0.5]

def oracle(args,single=False):
    n,f,change,m,dt=args
    n,f=int(n),int(f)
    code=0
    if not 0<=n<=(96 if single else 32):
        code,n=-5,0
    last=6+(n if single else 3*n)
    first=last-5
    code=code or (-1 if f<first else -2 if f>last else 0)
    inputs=(TAPE*((last+2)//3))[:2*last]
    if not code and str(change).lower()=="true":
        inputs[2*f-2:2*f]=[m,dt]
    frames=reference(inputs,range(1,last+1))["history"]
    selected=dict(tag="None",values=[]) if code else dict(tag="Some",values=[frames[f]["scene"]])
    return dict(code=code,first=first,last=last,selected=selected,latest=frames[last]["scene"])

class Rolling(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        src=Path(tmp.name)/"src"
        shutil.copytree(APP.parent,src)
        with (src/"App.sun").open("a") as out:
            out.write(EXTRA)
        cls.module=src.parent/"rolling.slb"
        cls.sha=compare.prepare(src/"App.sun",cls.module)
        shutil.rmtree(src)

    def invoke(self,name,args):
        info,out,p=compare.execute(self.module,self.sha,name,[str(x).lower() for x in args],[])
        self.assertEqual(info["status"],0)
        self.memory=p["memory"]
        return json.loads(out)

    def test_positions(self):
        for n in (0,1,2,4,8,32):
            for f in range(3*n,3*n+8):
                for change in (True,False):
                    args=[n,f,change,1,0.25]
                    self.assertEqual(self.invoke("RollingFrames",args),oracle(args),args)

    def test_atomic(self):
        for k,f in [(0,0),(0,7),(0,MAX),(2,5),(3,6),(4,1)]:
            self.assertTrue(self.invoke("LimitTest",[k,f]),(k,f))

    def test_maximum(self):
        self.assertTrue(self.invoke("LimitTest",[1,MAX]))

    def test_carry(self):
        inputs=TAPE*2+[3,1,1,0.5,2,0.25]+TAPE
        inputs[2:4]=[2,0.5]
        self.assertEqual(self.invoke("Carry",[]),reference(inputs,range(1,13))["history"][12]["scene"])

    def test_memory(self):
        peaks=[]
        for n in (8,16,32):
            self.invoke("RollingFrames",[n,6+3*n,False,0,0])
            self.assertEqual(self.memory["live_bytes"],0)
            self.assertEqual(self.memory["allocations"],self.memory["releases"])
            peaks.append(self.memory["peak_bytes"])
        self.assertEqual(len(set(peaks)),1)

    def test_rejection(self):
        for n,f,m,t in [(1,5,5,"2e38"),(1,6,3,1),(2,7,1,-1),(-1,1,1,1),(33,1,1,1)]:
            args=[n,f,True,m,t]
            self.assertEqual(self.invoke("RollingFrames",args),oracle(args))

    def test_report(self):
        report=regress.run(DEMO/"rolling.json",APP,version=3)
        self.assertEqual(report["counts"]["pass"],12)
        self.assertEqual(report,json.loads((ROOT/"docs/agent/rolling.json").read_text()))

if __name__=="__main__":
    unittest.main()
