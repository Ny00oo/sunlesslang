import copy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import benchmark as b


class BenchmarkTests(unittest.TestCase):
    def test_nearest_rank(self):
        self.assertEqual(b.distribution(range(100, 0, -1)), dict(p50=50, p95=95, p99=99))

    def test_paired_frames_and_budget(self):
        run = b.trial("1000 500\n1 16 a\n15 1 b", 2)
        result = b.summarize([run], 60)
        self.assertEqual(result["frame_ns"]["p50"], 16000000)
        self.assertEqual(result["over_budget"], 1)
        self.assertEqual(result["peak_bytes"], 500)
        with self.assertRaises(ValueError):
            b.summarize([run, dict(run, frames="different")], 60)

    def test_bad_samples(self):
        for rows in ("1 1 a", "0 1 a\n2 1 b", "1 1 a\n2 1 a"):
            with self.assertRaises(ValueError):
                b.trial("1000 500\n"+rows, 2)
        with self.assertRaises(ValueError):
            b.trial("1000 500\n"+"\n".join(f"1 1 {i}" for i in range(60))+"\n1 1 1", 61)

    def test_quarter_resolution_motion(self):
        rows = [f"1 1 {i}" for i in range(60)]
        rows[25] = rows[24]
        data = "1000 500\n"+"\n".join(rows*2)
        b.trial(data, 120, quarter_3d=True)
        with self.assertRaises(ValueError):
            b.trial(data, 120)
        rows[26] = rows[25]
        with self.assertRaises(ValueError):
            b.trial("1000 500\n"+"\n".join(rows*2), 120, quarter_3d=True)

    def test_incompatible_reports(self):
        a = dict(schema=1, system={}, build={}, workload={}, results={"2d": {"frames": "a"}})
        for key in ("schema", "system", "build", "workload", "results"):
            other = copy.deepcopy(a)
            other[key] = {"2d": {"frames": "b"}}
            with self.assertRaises(ValueError):
                b.compare(a, other)


if __name__ == "__main__":
    unittest.main()
