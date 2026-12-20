"""M5.3 reference by permutation, VM execution and rollback."""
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
from itertools import permutations, product

PAIRS=[(0,1),(0,2),(1,2)]
KINDS=range(1,5)
READ={1:{1,2},2:{2},3:{1},4:{2}}
WRITE={1:{1},2:{2},3:{1},4:set()}

def reference(tasks,edges):
    result=dict(code=0,first=0,second=0,third=0,pair=0,resource=0,failedSlot=0)
    orders=[o for o in permutations(range(3))
            if all(not e or (o.index(i)<o.index(j))==(e==1)
                   for (i,j),e in zip(PAIRS,edges))]
    if not orders:
        return dict(result,code=-3)
    for i,j in PAIRS:
        a,b=tasks[i],tasks[j]
        conflicts=(WRITE[a]&READ[b])|(WRITE[b]&READ[a])
        if conflicts and len({o.index(i)<o.index(j) for o in orders})==2:
            return dict(result,code=-4,pair=10*(i+1)+j+1,resource=min(conflicts))
    first,second,third=[i+1 for i in min(orders)]
    return dict(result,first=first,second=second,third=third)

def batch():
    fields,body,values=[],[],[]
    for i,(b,c) in enumerate(product(KINDS,repeat=2)):
        fields.append(f"p{i}:S.Plan")
        body.append(f"run t{i}:S.Plan := (PlanFrame [x {b} {c} ab ac bc] [] [])")
        values.append(f"p{i} := t{i}")
    return f"""
pub record Plans [{' '.join(fields)}] end
pub proc GraphBatch
  in [x:I32 ab:I32 ac:I32 bc:I32] read [] edit [] fx [] out Plans
  do
    {' '.join(body)}
  give (make Plans [{' '.join(values)}])
end
"""

class Scheduler(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        src=Path(tmp.name)/"src"
        shutil.copytree(DEMO/"src",src)
        with (src/"App.sun").open("a") as f:
            f.write(batch())
        cls.module=src.parent/"batch.slb"
        cls.sha=compare.prepare(src/"App.sun",cls.module)
        shutil.rmtree(src)

    def invoke(self,name,*args):
        summary,out,p=compare.execute(self.module,self.sha,name,[str(x).lower() for x in args],[])
        self.assertEqual(summary["status"],0)
        self.calls={r["name"]:r["entries"] for r in p["functions"]}
        return json.loads(out)

    def test_all_graphs(self):
        for a in KINDS:
            for edges in product((-1,0,1),repeat=3):
                actual=self.invoke("GraphBatch",a,*edges)
                for i,(b,c) in enumerate(product(KINDS,repeat=2)):
                    self.assertEqual(actual[f"p{i}"],reference((a,b,c),edges),((a,b,c),edges))

    def test_preflight(self):
        for edge,code in [((1,-1,1),-3),((0,0,0),-4),((-2147483648,1,1),-2)]:
            r=self.invoke("RunFrame",1,2,3,*edge,True,-1)
            self.assertEqual(r["plan"]["code"],code)
            for name in ("World.Time","Components.Apply"):
                self.assertEqual(self.calls.get(name,0),0)

    def test_order(self):
        for ab,x in [(-1,13),(1,12.5),(-1,13)]:
            r=self.invoke("RunFrame",1,2,3,ab,1,0,False,0.5)
            self.assertEqual(r["position"]["values"][0]["x"],x)
            self.assertEqual(self.calls["World.Time"],1)
            self.assertEqual(self.calls["Components.Apply"],3)

    def test_pause(self):
        r=self.invoke("RunFrame",1,2,3,-1,1,0,True,0.5)
        self.assertEqual(r["clocks"],dict(ui=0.5,simulation=0))
        self.assertEqual(self.calls.get("Components.Apply",0),0)

    def test_rollback(self):
        r=self.invoke("RunFrame",3,2,4,1,0,1,False,"2e38")
        self.assertEqual(self.calls["Components.Apply"],2)
        self.assertEqual(r["plan"]["failedSlot"],2)
        self.assertEqual(r["position"]["values"][0]["x"],10)
        self.assertEqual(r["clocks"],dict(ui=0,simulation=0))

    def test_report(self):
        d=regress.run(DEMO/"scheduler.json",DEMO/"src/App.sun",version=3)
        self.assertEqual(d["counts"]["pass"],13)
        self.assertEqual(d,json.loads((ROOT/"docs/agent/scheduler.json").read_text()))

if __name__=="__main__":
    unittest.main()
