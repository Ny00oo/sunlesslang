"""Compare the Sunless cost planner with exhaustive partition selection."""
import errno
import itertools
from pathlib import Path
import shutil
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from range_cost import plan
from partial import ReaderCase, MAX
from rows import triple
from loading import failed
from texture import image

class Balanced(ReaderCase):
    def setUp(self):
        super().setUp()
        self.row=bytes(range(160))
        self.file.write_bytes(image(40,2,self.row[::-1]+self.row))

    def check(self,cols,**opts):
        p=plan(cols)
        self.assertEqual(self.call("SampleBalanced",1,*cols,**opts),triple(self.row,cols),cols)
        self.assertEqual(self.stats["read_at_calls"],1+p["reads"],cols)
        self.assertEqual(self.stats["direct_bytes"],28+p["pixel_bytes"],cols)
        self.assertLessEqual(self.stats["direct_bytes"],92)
        self.assertEqual(self.stats["readers_opened"],1)
        self.assertEqual(self.stats["slice_bytes"],0)

    def test_grid(self):
        for a,b in itertools.product(range(12),repeat=2):
            self.check((a+b,0,a))

    def test_order(self):
        for xs in [(1,10,16),(2,10,18),(3,12,19),(1,12,21),(0,10,20),(1,1,12)]:
            for cols in sorted(set(itertools.permutations(xs))):
                self.check(cols)

    def test_source(self):
        for cols in [(2,9,17),(2,11,18),(2,14,30)]:
            self.check(cols,source=True)

    def test_limits(self):
        for args in [(MAX,0,1,3),(0,MAX,0,1),(0,MAX,MAX,MAX),(1,39,40,38),(0,0,39,MAX)]:
            self.assertEqual(self.call("SampleBalanced",*args),failed(-15))
            self.assertEqual(self.stats["direct_bytes"],28)

    def test_fault(self):
        self.file.write_bytes(image(40,1,self.row))
        self.assertEqual(self.call("SampleBalanced",0,16,8,0,fault="balanced_right"),failed(errno.EIO))
        self.assertEqual(self.stats["read_at_calls"],3)

    def test_stale(self):
        self.assertEqual(self.call("SampleBalanced",1,2,18,35,fault="truncate"),failed(errno.ESTALE))

    def test_short(self):
        self.check((0,9,15),fault="short")

    def test_offline(self):
        shutil.rmtree(self.src.parent)
        self.check((38,8,0))

if __name__=="__main__":
    unittest.main()
