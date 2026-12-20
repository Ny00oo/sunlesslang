"""M5.8 single-frame retention, full batch equivalence and atomic errors."""
from itertools import product
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from rolling import APP, DEMO, ROOT, compare, oracle, regress

EXTRA="""
pub proc Equivalent
  in [a:I32 b:I32 c:I32 prefix:I32] read [] edit [] fx [] out Bool
  do
    let seed:R.Tape := (Inputs 1 0.5 0 1.0 2 0.5)
    run demo:R.Recording := (RecordDemo [seed] [] [])
    run start:H.Window := (H.Start [(get demo initial) seed seed] [] [])
    var one:H.Window := start
    for i from 0 until prefix do
      run extra:I32 := (H.Step [(Command 1 0.25)] [] [one])
      when (ne extra 0) do return false end
    end
    var batch:H.Window := one
    let tape:R.Tape := (Inputs a 0.25 b 0.5 c 1.0)
    run all:I32 := (H.Push [tape] [] [batch])
    run x:I32 := (H.Step [(get tape first)] [] [one])
    run y:I32 := (H.Step [(get tape second)] [] [one])
    run z:I32 := (H.Step [(get tape third)] [] [one])
    run check:I32 := (R.CheckChain [(get one chain)] [] [])
  give (and (eq one batch) (and (eq check 0) (eq (min all (min x (min y z))) 0)))
end

pub proc StepLimit
  in [kind:I32] read [] edit [] fx [] out Bool
  do
    let seed:R.Tape := (Inputs 1 0.5 0 1.0 2 0.5)
    run demo:R.Recording := (RecordDemo [seed] [] [])
    run start:H.Window := (H.Start [(get demo initial) seed seed] [] [])
    var win:H.Window := start
    when (eq kind 1) do
      set win := (with win [last := 18446744073709551614])
      let old:H.Window := win
      run blocked:I32 := (H.Push [seed] [] [win])
      when (or (ne blocked -4) (ne win old)) do return false end
      run last:I32 := (H.Step [(get seed first)] [] [win])
      when (or (ne last 0) (ne (get win last) 18446744073709551615)) do return false end
    end
    when (eq kind 2) do set win := (with win [last := 5]) end
    when (eq kind 3) do
      let chain:R.Chain := (get win chain)
      set win := (with win [chain := (with chain [right := (get chain left)])])
    end
    let before:H.Window := win
    run status:I32 := (H.Step [(get seed first)] [] [win])
  give (and (eq before win) (eq status (if (eq kind 1) -4 -3)))
end
"""
class Step(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        src=Path(tmp.name)/"src"
        shutil.copytree(APP.parent,src)
        with (src/"App.sun").open("a") as out:
            out.write(EXTRA)
        cls.module=src.parent/"step.slb"
        cls.sha=compare.prepare(src/"App.sun",cls.module)
        shutil.rmtree(src)

    def invoke(self,name,args):
        info,out,p=compare.execute(self.module,self.sha,name,[str(x).lower() for x in args],[])
        self.assertEqual(info["status"],0)
        self.memory=p["memory"]
        self.calls={r["name"]:r["entries"] for r in p["functions"]}
        return json.loads(out)

    def test_batch(self):
        for a,b,c in product(range(6),repeat=3):
            args=[a,b,c,(a+b+c)%3]
            self.assertTrue(self.invoke("Equivalent",args),args)

    def test_intermediate(self):
        for n in range(1,7):
            for frame in range(n,n+8):
                for change in (True,False):
                    args=[n,frame,change,1,0.25]
                    self.assertEqual(self.invoke("StepFrames",args),oracle(args,True),args)

    def test_limits(self):
        for kind in (1,2,3):
            self.assertTrue(self.invoke("StepLimit",[kind]))

    def test_rejected_frame(self):
        for mode,dt in [(1,-1),(3,1),(4,1),(5,"2e38")]:
            args=[2,7,True,mode,dt]
            self.assertEqual(self.invoke("StepFrames",args),oracle(args,True))

    def test_cost(self):
        peaks=[]
        for n in (24,48,96):
            args=[n,n+6,False,0,0]
            self.assertEqual(self.invoke("StepFrames",args),oracle(args,True))
            self.assertEqual(self.calls["Scheduler.Frame"],12+7*n)
            self.assertEqual(self.memory["live_bytes"],0)
            self.assertEqual(self.memory["allocations"],self.memory["releases"])
            peaks.append(self.memory["peak_bytes"])
        self.assertEqual(len(set(peaks)),1)

    def test_cli_limit(self):
        for n in (-1,97):
            args=[n,1,True,1,1]
            self.assertEqual(self.invoke("StepFrames",args),oracle(args,True))

    def test_report(self):
        report=regress.run(DEMO/"step.json",APP,version=3)
        self.assertEqual(report["counts"]["pass"],12)
        self.assertEqual(report,json.loads((ROOT/"docs/agent/step.json").read_text()))

if __name__=="__main__":
    unittest.main()
