"""M5.4 full-state checks with exactly representable small steps."""
import json
from itertools import product
from pathlib import Path
import sys
import tempfile
import unittest

ROOT=Path.cwd()
sys.path.insert(0,str(ROOT/"tools"))
import regress
from regress import compare
DEMO=ROOT/"examples/engine"
APP=DEMO/"src/App.sun"

def reference(args,names=("first","second","third")):
    """Oracle for the demo presets at small dyadic dt or the explicit overflow case."""
    x,y,v,sim,ui=10,2,4,0,0
    history={}
    def column(a,b):
        return dict(first=dict(tag="Some",values=[dict(x=a,y=b)]),second=dict(tag="None",values=[]))
    for name,m,t in zip(names,args[::2],args[1::2]):
        mode,dt=int(m),float(t)
        code={3:-4,4:-3}.get(mode,0 if mode in (0,1,2,5) else -1)
        if not code and dt<0:
            code=-5
        if mode==5 and dt==2e38:
            code=-6
        order=(1,2,3) if mode in (2,5) else (2,1,3)
        if code not in (0,-6):
            order=(0,0,0)
        if not code:
            ui+=dt
            if mode:
                sim+=dt
                if mode!=5:
                    x+=min(8,v+(2*dt if mode==1 else 0))*dt
                    y-=2*dt
                v+=2*dt
                x+=dt
        plan=dict(code=code,first=order[0],second=order[1],third=order[2],
                  pair=12 if code==-4 else 0,resource=2 if code==-4 else 0,
                  failedSlot=2 if code==-6 else 0)
        registry=dict(first=dict(tag="Bare",values=[1]),second=dict(tag="Free",values=[1]),
                      clocks=dict(simulation=sim,ui=ui))
        scene=dict(registry=registry,positions=column(x,y),velocities=column(v,-2))
        history[name]=dict(plan=plan,scene=scene)
    return dict(firstDifference=0,history=history)

class Replay(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.module=Path(tmp.name)/"record.slb"
        cls.sha=compare.prepare(APP,cls.module)

    def invoke(self,entry,args):
        info,out,p=compare.execute(self.module,self.sha,entry,list(map(str,args)),[])
        self.assertEqual(info["status"],0)
        self.calls={r["name"]:r["entries"] for r in p["functions"]}
        return out

    def test_all_presets(self):
        for a,b,c in product(range(6),repeat=3):
            args=[a,0.5,b,0.25,c,1]
            self.assertEqual(json.loads(self.invoke("ReplayFrames",args)),reference(args),args)
            self.assertEqual(self.calls["Scheduler.Frame"],6)

    def test_repeat(self):
        args=[1,0.1,2,0.3,1,0.2]
        out=self.invoke("ReplayFrames",args)
        self.assertEqual(json.loads(out)["firstDifference"],0)
        for _ in range(5):
            self.assertEqual(self.invoke("ReplayFrames",args),out)

    def test_resume(self):
        for m,t in [(1,-1),(5,"2e38"),(99,1),(3,1),(4,1)]:
            args=[1,0.5,m,t,2,0.5]
            r=json.loads(self.invoke("ReplayFrames",args))
            self.assertEqual(r,reference(args))
            h=r["history"]
            self.assertEqual(h["first"]["scene"],h["second"]["scene"])
            self.assertNotEqual(h["second"]["scene"],h["third"]["scene"])

    def test_first_difference(self):
        original=[1,0.5]*3
        for i in range(3):
            new=original.copy()
            new[2*i+1]=1
            self.assertEqual(json.loads(self.invoke("CompareReplay",original+new)),i+1)

    def test_reconvergence(self):
        a,b=[0,1,0,2,1,1],[0,2,0,1,1,1]
        self.assertEqual(reference(a)["history"]["third"],reference(b)["history"]["third"])
        self.assertEqual(json.loads(self.invoke("CompareReplay",a+b)),1)

    def test_plan_only(self):
        a,b=[1,0.5,3,1,1,1],[1,0.5,4,1,1,1]
        self.assertEqual(json.loads(self.invoke("CompareReplay",a+b)),2)
        b[2:4]=[3,2]
        self.assertEqual(json.loads(self.invoke("CompareReplay",a+b)),0)

    def test_report(self):
        report=regress.run(DEMO/"replay.json",self.module,version=3)
        self.assertEqual(report["counts"]["pass"],12)
        self.assertEqual(report,json.loads((ROOT/"docs/agent/replay.json").read_text()))

if __name__=="__main__":
    unittest.main()
