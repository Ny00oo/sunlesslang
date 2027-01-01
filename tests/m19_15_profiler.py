"""Black-box profiles, including worker shutdown and interrupted execution."""
import json
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM, WIN

try:
    import jsonschema
except ImportError:
    jsonschema=None


class Profiler(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder=Path(tmp.name)
        for name in ('AsyncResources','Streaming','ParallelNavigation','ParallelMotion','ParallelPhysics'):
            src=name+'.sun'
            (cls.folder/src).write_bytes((ROOT/'examples'/src).read_bytes())
            sp.run([CLI,'build',src,*(['-o'] if WIN else []),name+'.slb'],
                   cwd=cls.folder,check=True,timeout=60)

    def report(self,name,n=4,mode='json-v3',extra=(),status=0):
        env=dict(os.environ)
        env.pop('SUNLESS_AUDIT',None)
        env.pop('SUNLESS_PROFILE',None)
        if mode: env['SUNLESS_PROFILE']=mode
        p=sp.run([VM,'--threads',str(n),'--allow','console.write',*extra,
                  'exec',name+'.slb','Main'],env=env,cwd=self.folder,capture_output=True,timeout=30)
        self.assertEqual(p.returncode,status,p.stderr[:300])
        if not status: self.assertEqual(p.stdout.strip(),b'0')
        if not mode:
            self.assertFalse(p.stderr)
            return
        rows=[json.loads(line) for line in p.stderr.splitlines() if line.startswith(b'{')]
        self.assertEqual(len(rows),1)
        row=rows[0]
        v={'json':1,'json-v2':2,'json-v3':3}[mode]
        self.assertEqual(row['schema'],f'sunless.vm.profile.v{v}')
        self.assertEqual(row['status'],status)
        if jsonschema:
            jsonschema.validate(row,json.loads((ROOT/f'spec/profile/v{v}.schema.json').read_text()))
        if v<3:
            self.assertNotIn('engine',row)
            return row
        e=row['engine']
        self.assertEqual(row['memory']['live_bytes'],0)
        self.assertLessEqual(e['thread_budget'],n)
        self.assertEqual([x['lane'] for x in e['threads']],list(range(e['thread_budget'])))
        for lane in e['threads']:
            self.assertGreater(lane['wall_ns'],0)
            self.assertTrue(0<=lane['cpu_permille']<=1000)
            for task in lane['tasks'].values():
                self.assertLessEqual(task['max_run_ns'],task['run_ns'])
                self.assertLessEqual(task['max_queue_ns'],task['queue_ns'])
        return row

    def test_work(self):
        for name,kind,count in [('ParallelMotion','motion',24),('ParallelPhysics','physics',128),
                                ('ParallelNavigation','navigation',65),('AsyncResources','job',1)]:
            for n in (1,2,4):
                e=self.report(name,n)['engine']
                self.assertEqual(sum(l['tasks'][kind]['count'] for l in e['threads']),count)
                self.assertEqual(sum(l['tasks']['render']['count'] for l in e['threads']),0)

    def test_stream(self):
        e=self.report('Streaming')['engine']
        r=e['resources']
        self.assertEqual((r['hits'],r['idle_hits'],r['misses'],r['evictions']),(1,1,2,2))
        self.assertEqual((r['async_requests'],r['published'],r['published_bytes']),(3,2,8))
        self.assertEqual((r['peak_cached_bytes'],r['peak_bytes']),(8,8))
        self.assertGreaterEqual(sum(l['tasks']['load']['count'] for l in e['threads']),2)

    def test_compat(self):
        for mode in (None,'json','json-v2'):
            self.report('AsyncResources',mode=mode)

    def test_reader(self):
        capture=self.folder/'capture.json'
        tool=ROOT/'tools/engine_profile.py'
        for encoding in ('utf-8','utf-16'):
            capture.write_text(json.dumps(self.report('Streaming')),encoding=encoding)
            result=sp.run([sys.executable,'-B',tool,capture],capture_output=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertIn(b'idle_hits=1',result.stdout)
        capture.write_text('{}',encoding='utf-8')
        self.assertEqual(sp.run([sys.executable,'-B',tool,capture],capture_output=True,timeout=10).returncode,2)

    def test_trap(self):
        r=self.report('ParallelMotion',1,extra=('--native-calls','100'),status=4)
        self.assertTrue(r['trapped'])
        self.assertEqual(r['failure']['code'],'SL-R009')


if __name__=='__main__':
    unittest.main()
