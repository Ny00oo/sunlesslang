"""Cross-check isolated SLB4 workers against ordinary execution."""
import json
from pathlib import Path
import subprocess as sp
import tempfile
import unittest
from m19_1_cpu import ROOT,CLI,VM,WIN

EXTRA="""
pub proc Restricted in [n:I32] read [] edit [] fx [console.write] out I32
  do
    var x:I32 := n
  give x
end

pub proc Ratio in [n:I32] read [] edit [] fx [] out I32
  do
    var x:I32 := (div 90 n)
  give x
end

pub proc Count in [n:I32] read [] edit [] fx [] out I32
  do
    var i:I32 := 0
    while (lt i n) do
      set i := (add i 1)
    end
  give i
end

pub proc DoubleIt in [n:I32] read [] edit [] fx [] out I32
  do
    var x:I32 := (add n n)
  give x
end

pub proc ObjectWork in [n:I32] read [] edit [] fx [] out I32
  do
    var items:List<I32> := (list<I32>)
    set items := (append (take items) n)
  give n
end
"""


class Batch(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.root=Path(temp.name)
        src=(ROOT/'examples/ParallelVm.sun').read_text(encoding='utf-8')
        (cls.root/'ParallelVm.sun').write_text(src,encoding='utf-8')
        sp.run([CLI,'build','ParallelVm.sun',*(['-o'] if WIN else []),'pure.slb'],
               cwd=cls.root,check=True,timeout=60)
        (cls.root/'ParallelVm.sun').write_text(src+EXTRA,encoding='utf-8')
        sp.run([CLI,'build','ParallelVm.sun',*(['-o'] if WIN else []),'demo.slb'],
               cwd=cls.root,check=True,timeout=60)
        raw=(cls.root/'demo.slb').read_bytes()
        (cls.root/'bad.slb').write_bytes(raw[:-1])

    def invoke(self,exe,*args,status=0):
        p=sp.run([exe,*map(str,args)],cwd=self.root,capture_output=True,timeout=25)
        self.assertEqual(p.returncode,status,(args,p.stdout[:300],p.stderr[:300]))
        return p.stdout

    def batch(self,fn,values,*flags,status=0,exe=VM):
        return json.loads(self.invoke(exe,*flags,'vm-batch','demo.slb',fn,*values,status=status))

    def test_scalar_module(self):
        result=json.loads(self.invoke(VM,'vm-batch','pure.slb','SumSquares',3,10,100))
        self.assertEqual([x['value'] for x in result['results']],[14,385,338350])

    def test_isolation(self):
        values=[10,1,100,0,33,10,5,2]
        ref=[int(self.invoke(VM,'exec','demo.slb','SumSquares',v)) for v in values]
        baseline=self.batch('SumSquares',values,'--single-thread')
        self.assertEqual(baseline['threads'],1)
        self.assertEqual([x['value'] for x in baseline['results']],ref)
        for exe in (CLI,VM):
            r=self.batch('SumSquares',values,'--threads',4,exe=exe)
            self.assertEqual(r['results'],baseline['results'])
            self.assertEqual([x['input'] for x in r['results']],values)
            self.assertEqual(r['results'][0]['peak_frames'],2)

    def test_traps(self):
        r=self.batch('Ratio',[3,0,-2],status=4)['results']
        self.assertEqual([x.get('value') for x in r],[30,None,-45])
        self.assertEqual(r[1]['error'],'division_by_zero')
        r=self.batch('DoubleIt',[2147483647,3,-2147483648],status=4)['results']
        self.assertEqual([x.get('error') for x in r],['overflow',None,'overflow'])
        self.assertEqual(r[1]['value'],6)

    def test_limits(self):
        r=self.batch('SumSquares',[0,10],'--max-frames',1,status=4)['results']
        self.assertEqual(r[0]['value'],0)
        self.assertEqual(r[1]['error'],'frames')
        r=self.batch('Count',[100000,1],'--steps',50,status=4)['results']
        self.assertEqual((r[0]['steps'],r[0]['error'],r[1]['value']),(50,'steps',1))
        self.invoke(VM,'--heap-mib',1,'vm-batch','demo.slb','Count',1,2,status=4)
        r=self.batch('Count',[1]*32,'--heap-mib',1,'--max-frames',1)
        self.assertEqual(r['steps_per_context'],500000)
        self.assertEqual(len(r['results']),32)
        r=self.batch('Count',[2147483647]*32,'--single-thread','--timeout-ms',1,status=4)
        self.assertIn('timeout',[v.get('error') for v in r['results']])

    def test_policy(self):
        for fn in ('Restricted','ObjectWork','Main','Missing'):
            self.invoke(VM,'vm-batch','demo.slb',fn,1,status=3)
        self.invoke(VM,'vm-batch','bad.slb','Count',1,status=3)
        for flags in (['--vm-unlimited'],['--steps',0],['--allow','console.write'],
                      ['--control','pipe'],['--renderer','auto']):
            self.invoke(CLI,*flags,'vm-batch','demo.slb','Count',1,status=2)
        for values in ([],[1]*33,['2147483648'],['-2147483649'],['1x'],['+3']):
            self.invoke(VM,'vm-batch','demo.slb','Count',*values,status=2)

    def test_reuse(self):
        inputs=[30000,0,12000,123]*8
        report=self.batch('Count',inputs,'--threads',4)
        self.assertEqual([x['value'] for x in report['results']],inputs)
        self.assertTrue(1<=report['active_lanes']<=report['threads'])


if __name__=='__main__':
    unittest.main()
