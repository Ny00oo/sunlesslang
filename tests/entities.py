"""M5.1 black-box lifecycle, exhaustion and store transaction tests."""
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
MAX=2**64-1

# Fixture builders only. The production CLI cannot set arbitrary generations.
EXTRA="""
pub record ProbeResult [
  found:Option<M.Body> removed:Bool repeated:Bool stale:Bool stable:Bool
  spawned:Option<E.Id> store:E.Store
] end

pub proc Probe
  in [index:I32 generation:U64 initial:U64] read [] edit [] fx [] out ProbeResult
  do
    let a:M.Body := (M.New 1.0 2.0 3.0 4.0)
    let b:M.Body := (M.New 5.0 6.0 7.0 8.0)
    let c:M.Body := (M.New 9.0 0.0 0.0 0.0)
    var store:E.Store := (make E.Store [
      first := (tag E.Slot Live initial a)
      second := (tag E.Slot Live initial b)
      clocks := (make W.Clocks [simulation := 1.0 ui := 2.0])])
    let original:E.Store := store
    let id:E.Id := (make E.Id [index := index generation := generation])
    let found:Option<M.Body> := (E.Find id store)
    run removed:Bool := (E.Destroy [id] [] [store])
    run twice:Bool := (E.Destroy [id] [] [store])
    run created:Option<E.Id> := (E.Spawn [c] [] [store])
    run stale:Bool := (E.Destroy [id] [] [store])
  give (make ProbeResult [
    found := found removed := removed repeated := twice stale := stale
    stable := (eq store original) spawned := created store := store])
end

pub record UpdateResult [ok:Bool unchanged:Bool store:E.Store] end
pub proc Update
  in [count:I32 paused:Bool dt:F32] read [] edit [] fx [] out UpdateResult
  do
    var store:E.Store := (E.Empty)
    when (gt count 0) do
      run a:Option<E.Id> := (E.Spawn [(M.New 10.0 1.0 1.0 0.0)] [] [store])
    end
    when (gt count 1) do
      run b:Option<E.Id> := (E.Spawn [(M.New 20.0 2.0 8.0 0.0)] [] [store])
    end
    let previous:E.Store := store
    run ok:Bool := (E.Step [paused dt] [] [store])
  give (make UpdateResult [ok := ok unchanged := (eq previous store) store := store])
end

pub proc Skip
  in [] read [] edit [] fx [] out Option<E.Id>
  do
    var store:E.Store := (with (E.Empty) [first := (tag E.Slot Retired)])
    run created:Option<E.Id> := (E.Spawn [(M.New 1.0 1.0 1.0 1.0)] [] [store])
  give created
end

pub proc BadBody
  in [] read [] edit [] fx [] out Bool
  do
    var store:E.Store := (E.Empty)
    run created:Option<E.Id> := (E.Spawn [(M.New (div 1.0 0.0) 0.0 0.0 0.0)] [] [store])
  give (and (eq store (E.Empty)) (eq created (tag Option<E.Id> None)))
end
"""

class Entities(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        root=Path(temp.name)
        src=root/"src"
        shutil.copytree(DEMO/"src",src)
        with (src/"App.sun").open("a") as out:
            out.write(EXTRA)
        cls.module=root/"probe.slb"
        cls.sha=compare.prepare(src/"App.sun",cls.module)
        shutil.rmtree(src)

    def invoke(self,name,*args):
        summary,out,p=compare.execute(self.module,self.sha,name,[str(x).lower() for x in args],[])
        self.assertEqual(summary["status"],0)
        self.calls={r["name"]:r["entries"] for r in p["functions"]}
        return json.loads(out)

    def test_suite(self):
        d=regress.run(DEMO/"entities.json",DEMO/"src/App.sun",version=3)
        self.assertEqual(d["counts"]["pass"],8)
        self.assertEqual(d,json.loads((ROOT/"docs/agent/entities.json").read_text()))

    def test_reuse(self):
        for i in [0,1]:
            for g in [1,2,2**32,MAX-1]:
                d=self.invoke("Probe",i,g,g)
                self.assertEqual(d["found"]["values"][0]["p"]["x"],1+4*i)
                self.assertTrue(d["removed"])
                self.assertFalse(d["repeated"] or d["stale"] or d["stable"])
                self.assertEqual(d["spawned"]["values"],[dict(index=i,generation=g+1)])
                changed,other=("first","second") if i==0 else ("second","first")
                self.assertEqual(d["store"][changed]["values"][1]["p"]["x"],9)
                self.assertEqual(d["store"][other]["values"][0],g)

    def test_invalid(self):
        for index,g in [(-1,1),(2,1),(0,0),(1,2),(0,MAX),(2147483647,1)]:
            d=self.invoke("Probe",index,g,1)
            self.assertTrue(d["stable"])
            self.assertFalse(d["removed"] or d["repeated"] or d["stale"])
            self.assertEqual(d["found"]["tag"],"None")
            self.assertEqual(d["spawned"]["tag"],"None")

    def test_retirement(self):
        for i,slot in enumerate(["first","second"]):
            d=self.invoke("Probe",i,MAX,MAX)
            self.assertTrue(d["removed"])
            self.assertFalse(d["repeated"] or d["stale"])
            self.assertEqual(d["store"][slot],dict(tag="Retired",values=[]))
            self.assertEqual(d["spawned"]["tag"],"None")

    def test_skip(self):
        self.assertEqual(self.invoke("Skip")["values"],[dict(index=1,generation=1)])

    def test_churn(self):
        d=self.invoke("Recycle",1000)
        self.assertEqual(d["values"],[dict(index=0,generation=1001)])
        self.assertEqual(self.calls["Entity.Destroy"],1000)
        self.assertEqual(self.calls["Entity.Spawn"],1001)

    def test_invalid_body(self):
        self.assertTrue(self.invoke("BadBody"))

    def test_step(self):
        for n in range(3):
            for paused in [True,False]:
                d=self.invoke("Update",n,paused,0.5)
                self.assertTrue(d["ok"])
                self.assertEqual(self.calls["World.Time"],1)
                self.assertEqual(self.calls.get("Motion.Integrate",0),0 if paused else n)
                self.assertEqual(d["store"]["clocks"],dict(ui=0.5,simulation=0 if paused else 0.5))
                for i,slot in enumerate(["first","second"]):
                    self.assertEqual(d["store"][slot]["tag"],"Live" if i<n else "Free")

    def test_rollback(self):
        for dt in [-1,1e38]:
            d=self.invoke("Update",2,False,dt)
            self.assertFalse(d["ok"])
            self.assertTrue(d["unchanged"])

if __name__=="__main__":
    unittest.main()
