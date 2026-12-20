"""M5.5 restored snapshots and replay of the remaining inputs."""
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from replay import APP, DEMO, ROOT, compare, reference, regress

EXTRA="""
pub proc Corrupt
  in [point:I32] read [] edit [] fx [] out R.Branch
  do
    let tape:R.Tape := (Inputs 1 0.5 0 1.0 1 0.5)
    run saved:R.Recording := (RecordDemo [tape] [] [])
    let h:R.History := (get saved history)
    let damaged:R.Checkpoint := (with (get h second) [scene := (get saved initial)])
    let broken:R.Recording := (with saved [history := (with h [second := damaged])])
    run result:R.Branch := (R.Rollback [broken point tape] [] [])
  give result
end

pub proc RestoreTest
  in [point:I32] read [] edit [] fx [] out Bool
  do
    var initial:C.Scene := (C.Empty)
    run first:Option<E.Id> := (C.Create [] [] [initial])
    run second:Option<E.Id> := (C.Create [] [] [initial])
    run added:Bool := (C.AttachPosition [(UnwrapId second) (make M.Position [x := 7.0 y := 8.0])] [] [initial])
    run removed:Bool := (C.Destroy [(UnwrapId first)] [] [initial])
    let tape:R.Tape := (Inputs 1 0.5 0 1.0 2 0.5)
    run saved:R.Recording := (R.Capture [initial tape] [] [])
    var target:C.Scene := (C.Empty)
    run ok:Bool := (R.Restore [saved point] [] [target])
    when (or (lt point 0) (gt point 3)) do
      return (and (not ok) (eq target (C.Empty)))
    end
    let h:R.History := (get saved history)
    let wanted:C.Scene := (if (eq point 0) initial (if (eq point 1) (get (get h first) scene)
      (if (eq point 2) (get (get h second) scene) (get (get h third) scene))))
    run result:R.Branch := (R.Rollback [saved point tape] [] [])
  give (and (and ok (eq target wanted)) (and (eq (get result code) 0) (eq saved (get result recording))))
end
"""

def oracle(args):
    p=int(args[0])
    original=args[1:7]
    valid=0<=p<=3
    combined=original[:2*p]+args[7+2*p:] if valid else original
    old=reference(original)["history"]
    new=reference(combined)["history"]
    diff=next((i for i,k in enumerate(old,1) if old[k]!=new[k]),0)
    return dict(code=0 if valid else -1,firstDifference=diff,mismatch=0,history=new)

class Rollback(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        src=Path(tmp.name)/"src"
        shutil.copytree(APP.parent,src)
        with (src/"App.sun").open("a") as out:
            out.write(EXTRA)
        cls.module=src.parent/"branch.slb"
        cls.sha=compare.prepare(src/"App.sun",cls.module)
        shutil.rmtree(src)

    def invoke(self,name,args):
        info,out,p=compare.execute(self.module,self.sha,name,list(map(str,args)),[])
        self.assertEqual(info["status"],0)
        self.calls={r["name"]:r["entries"] for r in p["functions"]}
        return json.loads(out)

    def test_restore(self):
        for p in [-2147483648,-1,0,1,2,3,4,2147483647]:
            self.assertTrue(self.invoke("RestoreTest",[p]))

    def test_suffix(self):
        for p in range(4):
            for m in range(6):
                for n in range(6):
                    args=[p,1,0.5,m,1,2,0.25,n,0.25,n,0.5,n,1]
                    self.assertEqual(self.invoke("RollbackFrames",args),oracle(args),args)
                    # Capture and Verify each execute three. Resume executes only 3-p.
                    self.assertEqual(self.calls["Scheduler.Frame"],9-p)

    def test_same(self):
        for p in range(4):
            args=[p]+[1,0.5,0,1,1,0.5]*2
            r=self.invoke("RollbackFrames",args)
            self.assertEqual(r,oracle(args))
            self.assertEqual(r["firstDifference"],0)

    def test_invalid_point(self):
        for p in [-1,4,2147483647]:
            args=[p,1,1,0,1,2,1,3,1,4,1,5,1]
            self.assertEqual(self.invoke("RollbackFrames",args),oracle(args))
            self.assertEqual(self.calls["Scheduler.Frame"],3)

    def test_corruption(self):
        for p in range(4):
            r=self.invoke("Corrupt",[p])
            self.assertEqual(r["code"],-2 if p>=2 else 0)
            self.assertEqual(r["mismatch"],2 if p>=2 else 0)
            self.assertEqual(r["firstDifference"],0 if p>=2 else 2)
            if p>=2:
                saved=r["recording"]
                self.assertEqual(saved["history"]["second"]["scene"],saved["initial"])

    def test_recover(self):
        for p in [1,2]:
            for mode,t in [(3,1),(4,1),(1,-1),(5,"2e38")]:
                args=[p,1,0.5,mode,t,1,1,0,1,mode,t,2,0.5]
                self.assertEqual(self.invoke("RollbackFrames",args),oracle(args))

    def test_report(self):
        report=regress.run(DEMO/"rollback.json",APP,version=3)
        self.assertEqual(report["counts"]["pass"],12)
        self.assertEqual(report,json.loads((ROOT/"docs/agent/rollback.json").read_text()))

if __name__=="__main__":
    unittest.main()
