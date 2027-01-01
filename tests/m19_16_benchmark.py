"""Replay the control data. CI never depends on machine speed."""
import json
from pathlib import Path
import sys
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import thread_benchmark as tb


class Scaling(unittest.TestCase):
    def setUp(self):
        self.report=json.loads((ROOT/'docs/benchmarks/m19.16-windows.json').read_bytes())

    def test_widths(self):
        self.assertEqual(tb.widths(2,2),[1,2])
        self.assertEqual(tb.widths(0,1),[1])
        self.assertEqual(tb.widths(14,20),[1,2,4,8,14,16,20])
        self.assertEqual(tb.widths(512,512)[-1],256)
        with self.assertRaises(ValueError):
            tb.widths(2,1)

    def test_replay(self):
        result=tb.summarize(self.report)
        self.assertEqual(result,self.report['summary'])
        self.assertFalse(result['reference'])
        for scene,table in result['scenes'].items():
            self.assertEqual(table['1']['speedup'],1)
            for n,row in table.items():
                samples=sorted(x for r in self.report['runs']
                               if r['scene']==scene and r['threads']==int(n) for x in r['frame_ns'])
                self.assertEqual(len(samples),360)
                self.assertEqual(row['frame_ns']['p95'],samples[341])

    def test_zorin_reference(self):
        report=json.loads((ROOT/'docs/benchmarks/m19.16-zorin-j4025.json').read_bytes())
        result=tb.summarize(report)
        self.assertTrue(result['reference'])
        self.assertEqual(result,report['summary'])
        self.assertEqual(result['images'],self.report['summary']['images'])
        self.assertEqual(sum(len(row['frame_ns']) for row in report['runs']),2160)

    def test_partial_or_extra(self):
        row=self.report['runs'].pop()
        with self.assertRaises(ValueError):
            tb.summarize(self.report)
        self.report['runs'].extend([row,row])
        with self.assertRaises(ValueError):
            tb.summarize(self.report)

    def test_corruption(self):
        row=self.report['runs'][0]
        for field,bad in [('load_ns',-1),('peak_bytes',0),('hashes','0'*960),
                          ('frame_ns',[0]*120),('threads',256),('cold_ns',1)]:
            old=row[field]
            row[field]=bad
            with self.assertRaises(ValueError):
                tb.summarize(self.report)
            row[field]=old

    def test_reference_gate(self):
        r=self.report
        r['runs']=[row for row in r['runs'] if row['threads']<=2]
        r['available']=dict(physical=2,logical=2)
        self.assertFalse(tb.summarize(r)['reference'])
        r['system'].update(os='Linux',arch='x86_64',cores=2,threads=2,
                           cpu='Intel Celeron J4025',gpu=['Intel UHD Graphics 600'])
        self.assertTrue(tb.summarize(r)['reference'])
        r['system']['gpu']=['other']
        self.assertFalse(tb.summarize(r)['reference'])


if __name__=='__main__':
    unittest.main()
