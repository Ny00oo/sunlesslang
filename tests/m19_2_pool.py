"""Exercise the actual CLI and VM native pool, with hard timeouts."""
import json
import subprocess as sp
import unittest
from m19_1_cpu import CLI,VM


class Pool(unittest.TestCase):
    def test_rounds(self):
        for exe in (CLI,VM):
            for args in ([],['--single-thread'],['--threads','1'],['--threads','4']):
                with self.subTest(exe=exe,args=args):
                    def query(command):
                        return json.loads(sp.check_output([exe,*args,command],timeout=20))
                    plan=query('--cpu-info')
                    pool=query('--pool-info')
                    self.assertEqual(pool,dict(threads=plan['threads'],workers=plan['threads']-1,
                        rounds=2,reused_workers=plan['threads']-1,fallback=False,checksum=100010000))
                    self.assertEqual(plan['workers'],0)

    def test_reject(self):
        for flags in [['--threads','0'],['--threads','4','--single-thread'],
                      ['--steps','100'],['--renderer','auto'],['--cpu-info']]:
            self.assertEqual(sp.run([CLI,*flags,'--pool-info'],timeout=10,capture_output=True).returncode,2)


if __name__=='__main__':
    unittest.main()
