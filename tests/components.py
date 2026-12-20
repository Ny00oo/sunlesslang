"""M5.2 component access, isolation and filtered movement."""
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest

ROOT=Path.cwd()
sys.path.insert(0,str(ROOT/"tools"))
import regress
from regress import compare
DEMO=ROOT/"examples/engine"

EXTRA="""
pub record PairCheck [ok:Bool unchanged:Bool scene:C.Scene] end

pub proc PairStep
  in [mask:I32 dt:F32] read [] edit [] fx [] out PairCheck
  do
    var s:C.Scene := (C.Empty)
    run one:Option<E.Id> := (C.Create [] [] [s])
    run two:Option<E.Id> := (C.Create [] [] [s])
    let a:E.Id := (UnwrapId one)
    let b:E.Id := (UnwrapId two)
    when (eq (rem mask 2) 1) do
      run pa:Bool := (C.AttachPosition [a (make M.Position [x := 1.0 y := 2.0])] [] [s])
    end
    when (eq (rem (div mask 2) 2) 1) do
      run va:Bool := (C.AttachVelocity [a (make M.Velocity [x := 1.0 y := 0.0])] [] [s])
    end
    when (eq (rem (div mask 4) 2) 1) do
      run pb:Bool := (C.AttachPosition [b (make M.Position [x := 10.0 y := 20.0])] [] [s])
    end
    when (eq (rem (div mask 8) 2) 1) do
      run vb:Bool := (C.AttachVelocity [b (make M.Velocity [x := 8.0 y := 0.0])] [] [s])
    end
    let previous:C.Scene := s
    run ok:Bool := (C.Step [false dt] [] [s])
  give (make PairCheck [ok := ok unchanged := (eq previous s) scene := s])
end

pub proc CheckAccess
  in [index:I32 generation:U64] read [] edit [] fx [] out Bool
  do
    var s:C.Scene := (C.Empty)
    run one:Option<E.Id> := (C.Create [] [] [s])
    let live:E.Id := (UnwrapId one)
    let id:E.Id := (make E.Id [index := index generation := generation])
    let p:M.Position := (make M.Position [x := 1.0 y := 2.0])
    let v:M.Velocity := (make M.Velocity [x := 3.0 y := 4.0])
    run wp:Bool := (C.AttachPosition [id p] [] [s])
    run wv:Bool := (C.AttachVelocity [id v] [] [s])
    run a:Bool := (C.AttachPosition [live p] [] [s])
    run b:Bool := (C.AttachVelocity [live v] [] [s])
    let prev:C.Scene := s
    let empty:Bool := (and (eq (C.GetPosition id s) (tag Option<M.Position> None))
                           (eq (C.GetVelocity id s) (tag Option<M.Velocity> None)))
    run dp:Bool := (C.DetachPosition [id] [] [s])
    run dv:Bool := (C.DetachVelocity [id] [] [s])
    run d:Bool := (C.Destroy [id] [] [s])
  give (and (and a b) (and empty (and (eq prev s) (not (or (or wp wv) (or d (or dp dv)))))))
end

pub proc EditCheck
  in [second:Bool] read [] edit [] fx [] out Bool
  do
    var s:C.Scene := (C.Empty)
    run one:Option<E.Id> := (C.Create [] [] [s])
    run two:Option<E.Id> := (C.Create [] [] [s])
    let id:E.Id := (UnwrapId (if second two one))
    let p:M.Position := (make M.Position [x := 1.0 y := 2.0])
    let v:M.Velocity := (make M.Velocity [x := 3.0 y := 4.0])
    run a:Bool := (C.AttachVelocity [id v] [] [s])
    run b:Bool := (C.AttachPosition [id p] [] [s])
    let full:C.Scene := s
    run dup:Bool := (C.AttachPosition [id (make M.Position [x := 99.0 y := 99.0])] [] [s])
    run dupV:Bool := (C.AttachVelocity [id (make M.Velocity [x := 99.0 y := 99.0])] [] [s])
    when (or (ne s full) (or dup dupV)) do return false end
    run dp:Bool := (C.DetachPosition [id] [] [s])
    run dp2:Bool := (C.DetachPosition [id] [] [s])
    when (ne (C.GetVelocity id s) (tag Option<M.Velocity> Some v)) do return false end
    run ap:Bool := (C.AttachPosition [id p] [] [s])
    run dv:Bool := (C.DetachVelocity [id] [] [s])
    run dv2:Bool := (C.DetachVelocity [id] [] [s])
    when (ne (C.GetPosition id s) (tag Option<M.Position> Some p)) do return false end
    run av:Bool := (C.AttachVelocity [id v] [] [s])
    when (or (ne s full) (or dp2 dv2)) do return false end
    run removed:Bool := (C.Destroy [id] [] [s])
    run newId:Option<E.Id> := (C.Create [] [] [s])
    let current:E.Id := (UnwrapId newId)
    let blank:Bool := (and (eq (C.GetPosition current s) (tag Option<M.Position> None))
                           (eq (C.GetVelocity current s) (tag Option<M.Velocity> None)))
    run fresh:Bool := (C.AttachPosition [current p] [] [s])
    run stale:Bool := (C.DetachPosition [id] [] [s])
    let safe:Bool := (and (not stale) (eq (C.GetPosition current s) (tag Option<M.Position> Some p)))
  give (and (and (and a b) (and dp dv)) (and (and ap av) (and (and removed blank) (and fresh safe))))
end

pub proc Invalid
  in [] read [] edit [] fx [] out Bool
  do
    var s:C.Scene := (C.Empty)
    run one:Option<E.Id> := (C.Create [] [] [s])
    let id:E.Id := (UnwrapId one)
    let prev:C.Scene := s
    run a:Bool := (C.AttachPosition [id (make M.Position [x := (div 0.0 0.0) y := 0.0])] [] [s])
    run b:Bool := (C.AttachVelocity [id (make M.Velocity [x := 1.0 y := (div 1.0 0.0)])] [] [s])
  give (and (eq s prev) (not (or a b)))
end
"""

class Components(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        root=Path(temp.name)
        src=root/"src"
        shutil.copytree(DEMO/"src",src)
        with (src/"App.sun").open("a") as out:
            out.write(EXTRA)
        cls.module=root/"components.slb"
        cls.sha=compare.prepare(src/"App.sun",cls.module)
        shutil.rmtree(src)

    def invoke(self,name,*args):
        summary,out,p=compare.execute(self.module,self.sha,name,[str(x).lower() for x in args],[])
        self.assertEqual(summary["status"],0)
        self.calls={r["name"]:r["entries"] for r in p["functions"]}
        return json.loads(out)

    def test_suite(self):
        d=regress.run(DEMO/"components.json",DEMO/"src/App.sun",version=3)
        self.assertEqual(d["counts"]["pass"],8)
        self.assertEqual(d,json.loads((ROOT/"docs/agent/components.json").read_text()))

    def test_combinations(self):
        for mask in range(16):
            d=self.invoke("PairStep",mask,0.5)
            self.assertTrue(d["ok"])
            self.assertEqual(self.calls["World.Time"],1)
            self.assertEqual(self.calls.get("Motion.Integrate",0),int(mask&3==3)+int(mask&12==12))
            for i,slot in enumerate(["first","second"]):
                bits=mask>>(2*i)
                p=d["scene"]["positions"][slot]
                v=d["scene"]["velocities"][slot]
                self.assertEqual(p["tag"],"Some" if bits&1 else "None")
                self.assertEqual(v["tag"],"Some" if bits&2 else "None")
                if bits&1:
                    self.assertEqual(p["values"][0]["x"],(1,10)[i]+((0.5,4)[i] if bits&2 else 0))
                if bits&2:
                    self.assertEqual(v["values"][0]["x"],(1,8)[i])

    def test_pause(self):
        d=self.invoke("Filter",True,True,True,0.5)
        self.assertEqual(d["clocks"],dict(ui=0.5,simulation=0))
        self.assertNotIn("Motion.Integrate",self.calls)

    def test_access(self):
        for args in [(-1,1),(2,1),(0,0),(1,1),(0,2),(0,2**64-1)]:
            self.assertTrue(self.invoke("CheckAccess",*args))

    def test_edits(self):
        for second in (False,True):
            self.assertTrue(self.invoke("EditCheck",second))

    def test_nonfinite(self):
        self.assertTrue(self.invoke("Invalid"))

    def test_rollback(self):
        for dt in (-1,1e38):
            d=self.invoke("PairStep",15,dt)
            self.assertFalse(d["ok"])
            self.assertTrue(d["unchanged"])

if __name__=="__main__":
    unittest.main()
