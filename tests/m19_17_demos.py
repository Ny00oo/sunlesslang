"""Build the standalone demos and exercise real windows when available."""
import json
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest

from m19_1_cpu import ROOT, CLI, VM, WIN

DEMOS={'ParallelDemo':('job',24),'AsyncResourceDemo':('load',2),
       'ParallelRenderDemo':('render',1),'ParallelPhysicsDemo':('physics',24)}
DISPLAY=WIN or bool(os.environ.get('SUNLESS_DEMO_CLI'))
PLAYER=Path(os.environ.get('SUNLESS_DEMO_CLI',CLI)).resolve()


def build(folder,name,src):
    Path(folder,name+'.sun').write_text(src,encoding='utf8')
    sp.run([CLI,'build',name+'.sun',*(['-o'] if WIN else []),name+'.slb'],
           cwd=folder,check=True,timeout=180)
    sp.run([VM,'verify',name+'.slb'],cwd=folder,check=True,timeout=30)


class Demos(unittest.TestCase):
    def play(self,folder,name,n,entry,frames,read=False):
        flags=['--steps','50000000','--allow','console.write']
        if read:
            flags+=['--allow-read','empty']
        env={k:v for k,v in os.environ.items() if not k.startswith('SUNLESS_')}
        env['SUNLESS_PROFILE']='json-v3'
        p=sp.run([PLAYER,'--threads',str(n),*flags,'exec',name+'.slb',entry],
                 cwd=folder,env=env,capture_output=True,timeout=90)
        self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),p.stderr[:500])
        report=json.loads(p.stderr.splitlines()[-1])
        self.assertEqual(report['memory']['live_bytes'],0)
        e=report['engine']
        self.assertEqual(e['render']['frame_calls'],frames)
        self.assertGreater(e['render']['draw_calls'],frames)
        self.assertEqual(len(e['threads']),e['thread_budget'])
        if e['thread_budget']>1:
            self.assertGreater(sum(l['tasks']['render']['count'] for l in e['threads']),0)
        return e

    def test_examples(self):
        for name,(kind,minimum) in DEMOS.items():
            with self.subTest(name=name), tempfile.TemporaryDirectory() as folder:
                build(folder,name,(ROOT/'examples'/(name+'.sun')).read_text(encoding='utf8'))
                denied=sp.run([VM,'exec',name+'.slb','Quick'],cwd=folder,capture_output=True,timeout=20)
                self.assertEqual(denied.returncode,5)
                if not DISPLAY:
                    continue
                for n in (1,2,4):
                    e=self.play(folder,name,n,'Quick',8)
                    if kind!='render':
                        self.assertGreaterEqual(sum(l['tasks'][kind]['count'] for l in e['threads']),minimum)
                    if kind=='load':
                        self.assertEqual(e['resources']['idle_hits'],1)

    @unittest.skipUnless(DISPLAY and os.environ.get('SUNLESS_ADVENTURES'),'external Adventures fixture')
    def test_adventures(self):
        src=Path(os.environ['SUNLESS_ADVENTURES']).read_text(encoding='utf-8-sig')
        anchor=' while true do\n run ms:I32 := (G.Frame [] [] [])'
        self.assertEqual(src.count(anchor),1)
        self.assertEqual(src.count(' let dt:I32 := (min 50 ms)'),1)
        # Keep the actual input and render paths. Bound only a temporary copy.
        probe=src.replace(anchor,' for probeIndex from 0 until 16 do\n'
            ' when (eq probeIndex 8) do set mode := 3 set t := 0 end\n'
            ' run ms:I32 := (G.Frame [] [] [])').replace(' let dt:I32 := (min 50 ms)',' let dt:I32 := 16')
        # The Linux C frontend reserves length. Rename this local only in the probe.
        if not WIN and 'let length:I32' in probe:
            self.assertEqual(probe.count('let length:I32'),1)
            self.assertEqual(probe.count(' length lowerLength)'),1)
            probe=probe.replace('let length:I32','let rockLength:I32').replace(
                ' length lowerLength)',' rockLength lowerLength)')
        with tempfile.TemporaryDirectory() as folder:
            Path(folder,'empty').mkdir()
            build(folder,'Game',probe)
            calls=[]
            for n in (1,2,4):
                e=self.play(folder,'Game',n,'Main',16,True)
                calls.append(e['render']['draw_calls'])
            self.assertEqual(len(set(calls)),1,calls)


if __name__=='__main__':
    unittest.main()
