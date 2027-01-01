import json
import subprocess as sp
import unittest
from m19_1_cpu import CLI,VM


class Sync(unittest.TestCase):
    def test_round(self):
        for exe in (CLI,VM):
            for args in ([],['--single-thread'],['--threads','4']):
                with self.subTest(exe=exe,args=args):
                    result=json.loads(sp.check_output([exe,*args,'--sync-info'],timeout=20))
                    plan=json.loads(sp.check_output([exe,*args,'--cpu-info'],timeout=20))
                    n=plan['threads']
                    self.assertEqual(result,dict(threads=n,visits=n,sum=7*n,snapshot_bytes_after=0))

    def test_reject(self):
        for args in [['--threads','0'],['--jobs-info'],['--steps','10'],['--pool-info']]:
            self.assertEqual(sp.run([CLI,*args,'--sync-info'],capture_output=True,timeout=10).returncode,2)


if __name__=='__main__':
    unittest.main()
