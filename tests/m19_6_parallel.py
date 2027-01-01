"""One source file, explicit host grant, isolated per-item outcomes."""
import subprocess as sp
import tempfile
import unittest
from pathlib import Path
from m19_1_cpu import ROOT, CLI, VM, WIN
from m19_5_vm import EXTRA

CHECKS = """
    let restricted:Text := "Restricted"
    run bad:I32 := (P.Job [] [restricted] [])
    when (not (eq bad 0)) do return 11 end
    let name:Text := "Ratio"
    run job:I32 := (P.Job [] [name] [])
    run denied:I32 := (P.Async [job 1 0] [] [])
    when (not (eq denied 0)) do return 12 end
    var items:List<I32> := (list<I32>)
    set items := (append (take items) 0)
    set items := (append (take items) 3)
    run ticket:I32 := (P.Parallel [job 100] [items] [])
    run answer:I32 := (P.Await [ticket 1] [] [])
    run zero:I32 := (P.Await [ticket 0] [] [])
    run failureCode:I32 := (P.Status [ticket 0] [] [])
    when (not (and (eq answer 30) (and (eq zero 0) (eq failureCode (sub 0 6))))) do return 13 end
    run released:Bool := (P.Release [ticket] [] [])
    run stale:I32 := (P.Status [ticket 1] [] [])
    when (not (and released (eq stale (sub 0 1)))) do return 14 end
    let countName:Text := "Count"
    run countJob:I32 := (P.Job [] [countName] [])
    run tiny:I32 := (P.Async [countJob 999 2] [] [])
    run empty:I32 := (P.Await [tiny 0] [] [])
    run exhausted:I32 := (P.Status [tiny 0] [] [])
    when (not (eq exhausted (sub 0 3))) do return 15 end
    run pending:I32 := (P.Async [countJob 999999 200000] [] [])
    run stopped:Bool := (P.Cancel [pending] [] [])
    run cancelled:I32 := (P.Status [pending 0] [] [])
    when (not (and stopped (eq cancelled (sub 0 2)))) do return 16 end
    run last:I32 := (P.Async [countJob 999999 200000] [] [])
  give (if (eq last 0) 17 0)
end
"""

class Parallel(unittest.TestCase):
    def test_programs(self):
        src = (ROOT/'examples/ParallelDemo.sun').read_text(encoding='utf-8')
        header, main = src.split('pub proc Main')
        checks = header + EXTRA + '\npub proc Main' + main.split('    let name')[0] + CHECKS
        with tempfile.TemporaryDirectory() as folder:
            for program, output in ((src,'demo.slb'), (checks,'checks.slb')):
                Path(folder, 'ParallelDemo.sun').write_text(program, encoding='utf-8')
                sp.run([CLI,'build','ParallelDemo.sun',*(['-o'] if WIN else []),output],
                       cwd=folder,check=True,timeout=60)
                cmd = ['exec',output,'Main']
                denied = sp.run([VM,*cmd],cwd=folder,capture_output=True,timeout=20)
                self.assertNotEqual(denied.returncode,0)
                for mode in (['--single-thread'],['--threads','2'],['--threads','4']):
                    p = sp.run([VM,*mode,'--allow','console.write',*cmd],
                               cwd=folder,capture_output=True,timeout=20)
                    self.assertEqual((p.returncode,p.stdout.strip()),(0,b'0'),(mode,p.stderr))

if __name__ == '__main__':
    unittest.main()
