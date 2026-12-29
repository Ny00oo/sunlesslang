"""Exercise the actual SLB4 3D physics without opening a window."""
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


class Physics(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = tmp.name
        for source in SRC.glob("*.sun"):
            shutil.copyfile(source, Path(tmp.name) / source.name)
        subprocess.run([CLI, "build", "PhysicsDemo.sun", *(["-o"] if WIN else []),
                        "PhysicsDemo.slb"], cwd=cls.folder, check=True, timeout=240)
        subprocess.run([VM, "verify", "PhysicsDemo.slb"], cwd=cls.folder, check=True)

    def call(self, entry, *args):
        return json.loads(subprocess.check_output(
            [VM, "exec", "PhysicsDemo.slb", entry, *map(str, args)], cwd=self.folder, timeout=30))

    def test_grid_ground_and_fixed_steps(self):
        self.assertEqual(self.call("Main"), 0)

    def test_fast_slide_jump_and_landing(self):
        self.assertEqual(self.call("Slide"), 0)

    def test_ceiling_invalid_grid_and_rollback(self):
        self.assertEqual(self.call("Limits"), 0)

    def test_ray_faces_and_nearest(self):
        for axis in range(3):
            for sign in (-1, 1):
                origin = [1, 1, 1]
                delta = [0, 0, 0]
                origin[axis] = 4 if sign < 0 else -2
                delta[axis] = 8 * sign
                hit = self.call("Probe", *origin, *delta)
                self.assertEqual((hit["code"], hit["index"], hit["t"]), (1, 1, .25))
                normal = [0, 0, 0]
                normal[axis] = -sign
                self.assertEqual(list(hit["normal"].values()), normal)
                self.assertEqual(list(hit["point"].values())[axis], 2 if sign < 0 else 0)

    def test_endpoints_ties_and_misses(self):
        for args, code, t, normal in [
                ((1, 1, 1, 0, 0, 0), 1, 0, (0, 0, 0)),
                ((1, 1, -3, 0, 0, 3), 1, 1, (0, 0, -1)),
                ((-1, -1, -1, 2, 2, 2), 1, .5, (-1, 0, 0)),
                ((9, 1, 1, 0, 0, 0), 0, 1, (0, 0, 0)),
                ((3, 1, -2, 0, 0, 8), 0, 1, (0, 0, 0)),
                ((0, 0, 0, 1000001, 0, 0), -1, 0, (0, 0, 0))]:
            with self.subTest(args=args):
                hit = self.call("Probe", *args)
                self.assertEqual((hit["code"], hit["t"], tuple(hit["normal"].values())),
                                 (code, t, normal))


if __name__ == "__main__":
    unittest.main()
