"""Exercise the actual SLB4 animation tracks and sprite playback."""
import json
import math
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


class Animation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = tmp.name
        for source in SRC.glob("*.sun"):
            shutil.copyfile(source, Path(tmp.name) / source.name)
        for name in ("AnimationProbe", "AnimationDemo"):
            subprocess.run([CLI, "build", name + ".sun", *(["-o"] if WIN else []),
                            name + ".slb"], cwd=cls.folder, check=True, timeout=240)
            subprocess.run([VM, "verify", name + ".slb"], cwd=cls.folder, check=True)

    def call(self, entry, *args):
        return json.loads(subprocess.check_output(
            [VM, "exec", "AnimationProbe.slb", entry, *map(str, args)], cwd=self.folder, timeout=30))

    def test_scene_and_rollback(self):
        self.assertEqual(self.call("Main"), 0)

    def test_controls(self):
        self.assertEqual(self.call("Control"), 0)

    def test_strip(self):
        for mode, order in enumerate(([2, 3, 4, 5, 5, 5, 5], [2, 3, 4, 5, 2, 3, 4],
                                      [2, 3, 4, 5, 4, 3, 2])):
            for i, index in enumerate(order):
                for tick in (2*i, 2*i+1):
                    self.assertEqual(self.call("Sprite", mode, 4, 2, tick),
                                     dict(index=index, x=index%4*16, y=index//4*8, w=16, h=8))
        self.assertEqual(self.call("Sprite", 2, 1, 3, 2147483647)["index"], 2)

    def test_invalid(self):
        for mode, count, hold in [(3, 1, 1), (0, 7, 1), (2, 0, 1), (0, 1, 0), (1, 6, 2147483647)]:
            self.assertEqual(self.call("Sprite", mode, count, hold, 0)["index"], -1)
        self.assertEqual(self.call("Pose", 0, 3, 0, 0)["tag"], "None")

    def test_easing_and_endpoints(self):
        for tick, curve, x in [(25, 0, 25), (25, 1, 15.625), (99, 2, 0), (100, 2, 100)]:
            self.assertEqual(self.call("Pose", tick, curve, 0, 0)["values"][0]["x"], x)

    def test_shortest_rotation(self):
        for start, end, delta in [(.875, .125, .25), (.125, .875, -.25), (0, .5, .5)]:
            for tick in (0, 17, 50, 81, 100):
                m = self.call("Pose", tick, 0, start, end)["values"][0]
                angle = math.tau * (start + delta*tick/100)
                scale = 1 + 2*tick/100
                for field, expected in zip("abcd", (math.cos(angle)*scale, math.sin(angle)*scale,
                                                    -math.sin(angle), math.cos(angle))):
                    self.assertAlmostEqual(m[field], expected, delta=0.00001)

    @unittest.skipUnless(WIN, "Windows GDI")
    def test_preview(self):
        output = subprocess.check_output([CLI, "--allow", "console.write", "exec",
                                          "AnimationDemo.slb", "Preview"], cwd=self.folder, timeout=30)
        self.assertEqual(json.loads(output)["tag"], "Ok")


if __name__ == "__main__":
    unittest.main()
