"""Cross-check compiled physics batches against an exhaustive rational oracle."""
from fractions import Fraction
import os
from pathlib import Path
import random
import subprocess as sp
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM, WIN


def oracle(body, walls, d):
    p, size = body[:d], body[d:2*d]
    v = [body[2*d+k]+body[3*d+k] for k in range(d)]
    contacts = []
    for i, wall in enumerate(walls):
        windows = []
        for k, speed in enumerate(v):
            lo = wall[k]-p[k]-size[k]
            hi = wall[d+k]+wall[k]-p[k]
            if speed:
                windows.append((*sorted((Fraction(lo,speed),Fraction(hi,speed))), k))
            elif not lo < 0 < hi:
                break
        else:
            enter = max((x for x,_,_ in windows), default=-1)
            leave = min((x for _,x,_ in windows), default=2)
            t = max(0,enter)
            if t <= 1 and leave > t:
                axis = next((k for a,_,k in windows if a==t),-1)
                contacts.append((t,i,axis))
    t, hit, axis = min(contacts, default=(1,-1,-1))
    result = [('Target','',hit),('Time','',int(t*1000000))]
    for k in range(d):
        normal = (-1 if v[k]>0 else 1) if k==axis else 0
        result += [('Position',f' {k}',p[k]+int(t*v[k])),
                   ('Velocity',f' {k}',0 if normal or (hit>=0 and axis<0) else v[k]),
                   ('Normal',f' {k}',normal)]
    return result


def source(d, bodies, walls):
    lines=['module Probe','use std.console.physics as P',
           'pub proc Main in [] read [] edit [] fx [console.write] out I32','  do']
    for name, rows in [('bodies',bodies),('walls',walls)]:
        lines.append(f'    var {name}:List<I32> := (list<I32>)')
        for row in rows:
            for x in row:
                lines.append(f'    set {name} := (append (take {name}) {x})')
    lines += [f'    run count:I32 := (P.Step{d}D [] [bodies walls] [])',
              f'    when (ne count {len(bodies)}) do return 1 end',
              '    set bodies := (append (take bodies) 7)',
              f'    run invalid:I32 := (P.Step{d}D [] [bodies walls] [])',
              '    when (ne invalid -1) do return 2 end']
    # Failed replacement must leave every previous result readable.
    for i, body in enumerate(bodies):
        for j,(fn,axis,expected) in enumerate(oracle(body,walls,d)):
            lines += [f'    run test{i}x{j}:I32 := (P.{fn} [{i}{axis}] [] [])',
                      f'    when (ne test{i}x{j} {expected}) do return {100+i*20+j} end']
    return '\n'.join(lines+['  give 0','end',''])


class Physics(unittest.TestCase):
    def check_program(self, name, src):
        with tempfile.TemporaryDirectory() as folder:
            Path(folder,name+'.sun').write_text(src,encoding='utf-8')
            sp.run([CLI,'build',name+'.sun',*(['-o'] if WIN else []),'test.slb'],
                   cwd=folder,check=True,timeout=60)
            for n in (1,2,4):
                mode=['--single-thread'] if n==1 else ['--threads',str(n)]
                p=sp.run([VM,*mode,'--allow','console.write','exec','test.slb','Main'],
                         cwd=folder,capture_output=True,env=dict(os.environ,SUNLESS_AUDIT='1'),timeout=30)
                self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),(n,p.stderr))
                self.assertIn(b'live_bytes=0',p.stderr)
            denied=sp.run([VM,'exec','test.slb','Main'],cwd=folder,capture_output=True,timeout=15)
            self.assertEqual(denied.returncode,5)

    def test_sparse(self):
        self.check_program('ParallelPhysics',(ROOT/'examples/ParallelPhysics.sun').read_text(encoding='utf-8'))

    def test_contacts(self):
        walls=[[10,10,3,3],[8,10,6,3],[10,10,3,3]]
        bodies=[[0,0,2,2,16,16,0,0], [10,10,2,2,2,3,1,1],
                [14,10,2,2,4,0,0,0], [0,8,2,2,12,0,0,0],
                [20,10,2,2,-6,0,0,0], [-999999990,10,2,2,999999999,0,0,0]]
        self.check_program('Probe',source(2,bodies,walls))

    def test_3d(self):
        rng=random.Random(1912)
        walls=[[0,0,4,2,2,1],[0,0,7,3,2,2]]
        walls += [[rng.randint(-10,10) for _ in range(3)]+[2,3,4] for _ in range(7)]
        bodies=[[0,0,-10,2,2,2,0,0,23,0,0,1],[1,1,11,1,1,1,0,0,-15,0,0,0]]
        bodies += [[rng.randint(-10,10) for _ in range(3)]+[2,3,2]+
                   [rng.randint(-18,18) for _ in range(3)]+[0,-1,1] for _ in range(6)]
        self.check_program('Probe',source(3,bodies,walls))

    def test_empty_world(self):
        self.check_program('Probe',source(2,[[1,2,3,4,5,6,0,-1]],[]))

if __name__=='__main__':
    unittest.main()
