"""CLI and VM thread budgets, including real affinity restrictions."""
import json
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
WIN=os.name=='nt'
CLI=ROOT/('sunless.exe' if WIN else 'sunless')
VM=ROOT/('sunless-vm.exe' if WIN else 'sunless-vm')


class Cpu(unittest.TestCase):
    def info(self,*args,exe=CLI):
        return json.loads(sp.check_output([exe,*args,'--cpu-info'],timeout=20))

    def test_budget(self):
        for exe in (CLI,VM):
            auto=self.info(exe=exe)
            self.assertEqual(auto,self.info('--threads','auto',exe=exe))
            cores,cpus=auto['physical_cores'],auto['logical_threads']
            self.assertTrue(0<=cores<=cpus)
            self.assertEqual(auto['threads'],min(256,cores or 1))
            self.assertEqual(auto['workers'],0)
            for n in (1,2,4,8,256):
                p=self.info('--threads',str(n),exe=exe)
                self.assertEqual(p['requested'],n)
                self.assertEqual(p['threads'],min(n,cpus or 1))
                self.assertEqual(p['single_thread'],p['threads']==1)
            self.assertEqual(self.info('--single-thread',exe=exe),self.info('--threads','1',exe=exe))

    def test_invalid(self):
        for value in ('','0','-1','+1','01','257','9999999999999999999','2.1',' 2','AUTO'):
            self.reject('--threads',value,'--cpu-info')
        for args in [('--threads',),('--threads','auto','--single-thread','--cpu-info'),
                     ('--single-thread','--single-thread','--cpu-info'),
                     ('--threads','4','check','CpuDemo.sun'),('--single-thread','verify','demo.slb'),
                     ('--steps','10','--cpu-info'),('--threads','1','--threads','2','run','CpuDemo.sun')]:
            self.reject(*args)

    def reject(self,*args):
        p=sp.run([CLI,*args],capture_output=True,timeout=10)
        self.assertEqual(p.returncode,2,args)

    def test_affinity(self):
        if WIN:
            import ctypes as c
            k=c.WinDLL('kernel32')
            handle=c.c_void_p(-1)
            mask,system=c.c_size_t(),c.c_size_t()
            self.assertTrue(k.GetProcessAffinityMask(handle,c.byref(mask),c.byref(system)))
            self.assertTrue(k.SetProcessAffinityMask(handle,c.c_size_t(mask.value & -mask.value)))
            self.addCleanup(k.SetProcessAffinityMask,handle,mask)
        else:
            old=os.sched_getaffinity(0)
            os.sched_setaffinity(0,{min(old)})
            self.addCleanup(os.sched_setaffinity,0,old)
        self.assertEqual(self.info()['logical_threads'],1)
        self.assertEqual(self.info('--threads','8')['threads'],1)

    def test_run(self):
        with tempfile.TemporaryDirectory() as td:
            src='CpuDemo.sun'
            (Path(td)/src).write_bytes((ROOT/'sunapps'/src).read_bytes())
            def call(exe,*args):
                return sp.check_output([exe,*args],cwd=td,timeout=40)
            call(CLI,'build',src,*(['-o'] if WIN else []),'demo.slb')
            for exe,command in [(CLI,['run',src]+([] if WIN else ['Main'])),(VM,['exec','demo.slb','Main'])]:
                expected=call(exe,*command)
                for flags in [['--single-thread'],['--threads','auto'],['--threads','4','--renderer','software']]:
                    self.assertEqual(call(exe,*flags,*command),expected)


if __name__=='__main__':
    unittest.main()
