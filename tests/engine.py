"""M5.0 headless frame behavior, replay, rejection and clock accounting."""
import json
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import unittest

ROOT=Path.cwd()
sys.path.insert(0,str(ROOT/"tools"))
import regress
from regress import compare
VM=compare.VM
DEMO=ROOT/"examples/engine"
SRC=DEMO/"src/App.sun"

def flatten(w):
    result=[]
    for name in ("first","second"):
        for field in ("p","v"):
            result.extend(w[name][field][axis] for axis in ("x","y"))
    return result+[w["clocks"]["simulation"],w["clocks"]["ui"]]

class Engine(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.module=Path(temp.name)/"world.slb"
        cls.digest=compare.prepare(SRC,cls.module)

    def invoke(self,entry,*args):
        summary,out,profile=compare.execute(self.module,self.digest,entry,
                                            [str(x).lower() for x in args],[])
        self.assertEqual(summary["status"],0)
        self.calls={r["name"]:r["entries"] for r in profile["functions"]}
        self.assertEqual(profile["files"]["direct_bytes"],0)
        return json.loads(out)

    def test_suite(self):
        d=regress.run(DEMO/"suite.json",self.module,version=3)
        self.assertEqual(d["counts"]["pass"],11)
        self.assertEqual(d,json.loads((ROOT/"docs/agent/engine.json").read_text()))

    def test_main(self):
        self.assertEqual(self.invoke("Main"),0)

    def test_pause_resume(self):
        w=self.invoke("Tick",True,0.5,4)["world"]
        self.assertNotIn("Motion.Integrate",self.calls)
        self.assertEqual(self.calls["World.Time"],1)
        result=self.invoke("Advance",False,0.25,*flatten(w))
        self.assertEqual(self.calls["Motion.Integrate"],2)
        self.assertEqual(self.calls["World.Time"],1)
        self.assertEqual(result["world"],self.invoke("Resume"))

    def test_zero(self):
        current=[1,2,-3,4,5,6,7,8,9,10]
        d=self.invoke("Advance",False,0,*current)
        self.assertTrue(d["accepted"])
        self.assertEqual(flatten(d["world"]),current)

    def test_rollback(self):
        previous=[10,0,1,1,20,1,8,0,0,2]
        for hold,dt in [(False,1e38),(False,-1),(True,-1)]:
            d=self.invoke("Advance",hold,dt,*previous)
            self.assertFalse(d["accepted"])
            self.assertEqual(flatten(d["world"]),previous)

    def test_replay(self):
        rng=random.Random(500)
        initial=[1,2,12,-9,5,6,-5,2,0,1]
        state=initial[:]
        for _ in range(48):
            dt=rng.choice([0,0.125,0.25,0.5,1.0])
            pause=rng.choice([False,True])
            d=self.invoke("Advance",pause,dt,*state)
            self.assertTrue(d["accepted"])
            if not pause:
                for i in [0,1,4,5]:
                    state[i]+=dt*min(8,max(-8,state[i+2]))
                state[8]+=dt
            state[9]+=dt
            self.assertEqual(flatten(d["world"]),state)

    def test_stream(self):
        for count in (0,1,13,1000):
            for pause in (False,True):
                d=self.invoke("Batch",count,pause)["values"][0]
                self.assertEqual(d["sumX"],count*(count-1)//2+(0 if pause else 2*count))
                self.assertEqual(self.calls["World.Time"],1)
                self.assertEqual(self.calls.get("Motion.Integrate",0),0 if pause else count)
                self.assertEqual(d["clocks"],dict(ui=2.5,simulation=0 if pause else 0.5))

    def test_stream_limits(self):
        for n in (-1,1001):
            self.assertEqual(self.invoke("Batch",n,False),dict(tag="None",values=[]))
            self.assertNotIn("World.Time",self.calls)

    def test_source_map(self):
        other=self.module.with_name("mapped.slb")
        d=json.loads(subprocess.check_output([VM,"build-map",SRC,other]))
        self.assertEqual(d["module_sha256"],self.digest)
        self.assertEqual({s["module"] for s in d["sources"]},{"Motion","World","Entity","Components","Scheduler","Replay","Rolling","App"})

if __name__=="__main__":
    unittest.main()
