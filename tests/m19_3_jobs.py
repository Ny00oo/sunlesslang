import json
import subprocess as sp
import unittest
from m19_1_cpu import CLI,VM


class Scheduler(unittest.TestCase):
    def test_graph(self):
        for exe in (CLI,VM):
            for args in ([],['--single-thread'],['--threads','4']):
                with self.subTest(exe=exe,args=args):
                    result=json.loads(sp.check_output([exe,*args,'--jobs-info'],timeout=20))
                    self.assertEqual(result['jobs'],65)
                    self.assertEqual(result['edges'],64)
                    self.assertEqual(result['checksum'],50000005000000)
                    self.assertTrue(1<=result['active_lanes']<=result['threads'])
                    if args==['--single-thread']:
                        self.assertEqual(result['threads'],1)

    def test_reject(self):
        for flags in [['--threads','0'],['--single-thread','--threads','2'],
                      ['--steps','10'],['--pool-info'],['--renderer','auto']]:
            self.assertEqual(sp.run([CLI,*flags,'--jobs-info'],capture_output=True,timeout=10).returncode,2)


if __name__=='__main__':
    unittest.main()
