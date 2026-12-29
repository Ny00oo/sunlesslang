"""Exercise the actual SLB4 particle and spell lifecycle."""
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


class Effects(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = tmp.name
        for source in SRC.glob("*.sun"):
            shutil.copyfile(source, Path(tmp.name) / source.name)
        for name in ("EffectProbe", "SpellDemo"):
            subprocess.run([CLI, "build", name + ".sun", *(["-o"] if WIN else []),
                            name + ".slb"], cwd=cls.folder, check=True, timeout=240)
            subprocess.run([VM, "verify", name + ".slb"], cwd=cls.folder, check=True)

    def call(self, entry, *args):
        return json.loads(subprocess.check_output(
            [VM, "exec", "EffectProbe.slb", entry, *map(str, args)], cwd=self.folder, timeout=30))

    def test_capacity_expiry_reuse(self):
        self.assertEqual(self.call("Main"), 0)

    def test_ring_closure_tint_and_invalid_radius(self):
        self.assertEqual(self.call("Geometry"), 0)

    def test_limits(self):
        for args in [(33, 1, 0, 0), (0, 5, 1, 0), (1, 241, 0, 0), (1, 0, 1, 0),
                     (1, 2, -1, 0), (1, 2, 3, 0), (1, 1, 1, 2147483647)]:
            self.assertEqual(self.call("Limits", *args), -1)
        self.assertEqual(self.call("Limits", 32, 240, 2, -1000000), 0)

    def test_deterministic_motion(self):
        self.assertEqual(self.call("Spark", 0, 0, 0, 30),
                         dict(x=130, y=207, tx=128, ty=206, radius=2, light=127))
        for mode in range(3):
            p = self.call("Spark", mode, -2147483648, 3, 40)
            self.assertEqual(p, self.call("Spark", mode, -2147483648, 3, 40))
            self.assertNotEqual(p, self.call("Spark", mode, 42, 3, 40))
        for i, t in [(-1, 1), (16, 5), (1, -1), (0, 60)]:
            self.assertEqual(self.call("Spark", 0, 4, i, t)["radius"], 0)

    def test_release_once(self):
        for a, b, expected in [(0, 59, 104), (59, 1, 1340), (59, 8, 1340),
                               (60, 29, 1340), (60, 30, 1504), (90, 89, 1504),
                               (180, 0, 1600), (2147483647, 1, 1600), (-1, 4, -1)]:
            self.assertEqual(self.call("Timeline", a, b), expected)

    def test_full_cycle(self):
        self.assertEqual(subprocess.check_output([VM, "exec", "SpellDemo.slb", "Smoke"],
                                                 cwd=self.folder, timeout=30).strip(), b"0")

    @unittest.skipUnless(WIN, "Windows GDI")
    def test_preview(self):
        output = subprocess.check_output([CLI, "--steps", "10000000", "--allow", "console.write",
                                          "exec", "SpellDemo.slb", "Preview"], cwd=self.folder, timeout=30)
        self.assertEqual(output.strip(), b"0")


if __name__ == "__main__":
    unittest.main()
