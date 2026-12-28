"""Exercise the actual SLB4 game loop without opening a window."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
WIN = os.name == "nt"
CLI = ROOT / ("sunless.exe" if WIN else "sunless")
VM = ROOT / ("sunless-vm.exe" if WIN else "sunless-vm")
SRC = ROOT / "examples/engine/src"


class Lifecycle(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = tmp.name
        for source in SRC.glob("*.sun"):
            shutil.copyfile(source, Path(tmp.name) / source.name)
        for name in ("FixedDemo", "LoopDemo"):
            subprocess.run([CLI, "build", name + ".sun", *(["-o"] if WIN else []),
                            name + ".slb"], cwd=cls.folder, check=True, timeout=240)
            subprocess.run([VM, "verify", name + ".slb"], cwd=cls.folder, check=True)

    def call(self, entry, *args):
        return json.loads(subprocess.check_output(
            [VM, "exec", "FixedDemo.slb", entry, *map(str, args)], cwd=self.folder, timeout=30))

    def test_scheduler_replay_pause_stop_rollback(self):
        self.assertEqual(self.call("Main"), 0)

    def test_rate_independence(self):
        for hz in (30, 60, 120):
            for ms in (1, 10, 25, 50):
                self.assertEqual(self.call("Count", hz, ms, 1000 // ms), hz)

    def test_overload_and_remainder(self):
        for hz in (30, 60, 120):
            for phase, ms in ((0, 0), (999, 1), (20, 33), (999, 1000), (999, 2147483647)):
                frame = self.call("Probe", hz, phase, ms)
                due, alpha = divmod(phase + ms * hz, 1000)
                self.assertAlmostEqual(frame.pop("dt"), 1 / hz)
                self.assertEqual(frame, dict(code=0, steps=min(8, due), dropped=max(0, due-8),
                                             alpha=alpha, render=True))

    def test_rejection(self):
        for hz, phase, ms, code in ((0, 0, 1, -10), (61, 0, 1, -10), (60, 0, -1, -11),
                                    (60, -1, 1, -11), (60, 1000, 1, -11)):
            self.assertEqual(self.call("Probe", hz, phase, ms),
                             dict(code=code, steps=0, dropped=0, dt=0, alpha=0, render=False))


if __name__ == "__main__":
    unittest.main()
