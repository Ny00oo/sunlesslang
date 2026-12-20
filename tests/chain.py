"""Six consecutive frames with an independent, unsegmented reference."""
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from replay import APP, DEMO, ROOT, compare, reference, regress

BASE=[1,0.5,0,1,1,0.5,1,0.5,0,1,2,0.5]
EXTRA="""
pub proc Damage
  in [kind:I32] read [] edit [] fx [] out Bool
  do
    let tape:R.Tape := (Inputs 1 0.5 0 1.0 2 0.5)
    run left:R.Recording := (RecordDemo [tape] [] [])
    run pair:R.Chain := (R.Extend [left tape] [] [])
    let right:R.Recording := (get pair right)
    let initial:C.Scene := (get right initial)
    let store:E.Store := (get initial registry)
    let clocks:W.Clocks := (get store clocks)
    let wrong:E.Store := (if (eq kind 1) (with store [clocks := (with clocks [ui := 42.0])])
      (with store [second := (tag E.Slot Free 2)]))
    let bad:C.Scene := (with initial [registry := wrong])
    var broken:R.Chain := pair
    when (le kind 2) do
      run other:R.Recording := (R.Capture [bad tape] [] [])
      set broken := (with pair [right := other])
    end
    when (eq kind 3) do
      let h:R.History := (get left history)
      set broken := (with pair [left := (with left [history := (with h [second := (get h first)])])])
    end
    when (eq kind 4) do
      let j:R.History := (get right history)
      set broken := (with pair [right := (with right [history := (with j [third := (get j first)])])])
    end
    run r:R.Revision := (R.Revise [broken 1 (Command 0 1.0)] [] [])
    let code:I32 := (if (le kind 2) -2 -3)
    let mismatch:I32 := (if (le kind 2) 0 (if (eq kind 3) 2 6))
  give (and (eq (get r chain) broken) (and (eq (get r code) code) (eq (get r mismatch) mismatch)))
end
"""

def oracle(args):
    frame=int(args[0])
    before=list(args[3:])
    after=before.copy()
    valid=1<=frame<=6
    if valid:
        after[2*frame-2:2*frame]=args[1:3]
    old=reference(before,range(1,7))["history"]
    new=reference(after,range(1,7))["history"]
    diff=next((k for k in old if old[k]!=new[k]),0)
    def segment(start):
        return dict(zip(("first","second","third"),[new[start+i] for i in range(3)]))
    return dict(code=0 if valid else -1,firstDifference=diff,mismatch=0,left=segment(1),right=segment(4))

class Chain(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        src=Path(tmp.name)/"src"
        shutil.copytree(APP.parent,src)
        with (src/"App.sun").open("a") as out:
            out.write(EXTRA)
        cls.module=src.parent/"chain.slb"
        cls.sha=compare.prepare(src/"App.sun",cls.module)
        shutil.rmtree(src)

    def invoke(self,name,args):
        info,out,p=compare.execute(self.module,self.sha,name,list(map(str,args)),[])
        self.assertEqual(info["status"],0)
        self.calls={r["name"]:r["entries"] for r in p["functions"]}
        return json.loads(out)

    def test_matrix(self):
        for frame in range(1,7):
            for original in range(6):
                for replacement in range(6):
                    base=BASE.copy()
                    base[2*frame-2]=original
                    args=[frame,replacement,0.5]+base
                    self.assertEqual(self.invoke("ChainFrames",args),oracle(args),args)
                    # Original + both checks + recomputed suffix.
                    self.assertEqual(self.calls["Scheduler.Frame"],18+7-frame)

    def test_boundary(self):
        for kind in (1,2):
            self.assertTrue(self.invoke("Damage",[kind]))
            self.assertEqual(self.calls.get("Replay.Verify",0),0)

    def test_invalid_history(self):
        for kind in (3,4):
            self.assertTrue(self.invoke("Damage",[kind]))

    def test_invalid_frame(self):
        for n in [-2147483648,0,7,2147483647]:
            args=[n,1,1]+BASE
            self.assertEqual(self.invoke("ChainFrames",args),oracle(args))
            self.assertEqual(self.calls["Scheduler.Frame"],6)

    def test_resume_after_rejection(self):
        for frame in (3,4):
            for m,t in [(1,-1),(5,"2e38"),(3,1),(4,1),(99,1)]:
                args=[frame,m,t]+BASE
                self.assertEqual(self.invoke("ChainFrames",args),oracle(args))

    def test_plan_only(self):
        base=BASE.copy()
        base[6]=3
        args=[4,4,0.5]+base
        result=self.invoke("ChainFrames",args)
        self.assertEqual(result,oracle(args))
        self.assertEqual(result["firstDifference"],4)

    def test_report(self):
        report=regress.run(DEMO/"chain.json",APP,version=3)
        self.assertEqual(report["counts"]["pass"],12)
        self.assertEqual(report,json.loads((ROOT/"docs/agent/chain.json").read_text()))

if __name__=="__main__":
    unittest.main()
