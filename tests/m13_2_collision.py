"""Exercise the actual SLB4 2D collision queries without opening a window."""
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


class Collision(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = tmp.name
        for source in SRC.glob("*.sun"):
            shutil.copyfile(source, Path(tmp.name) / source.name)
        subprocess.run([CLI, "build", "CollisionDemo.sun", *(["-o"] if WIN else []),
                        "CollisionDemo.slb"], cwd=cls.folder, check=True, timeout=240)
        subprocess.run([VM, "verify", "CollisionDemo.slb"], cwd=cls.folder, check=True)

    def call(self, entry, *args):
        return json.loads(subprocess.check_output(
            [VM, "exec", "CollisionDemo.slb", entry, *map(str, args)], cwd=self.folder, timeout=30))

    def test_scene_transforms_and_stale_handle(self):
        self.assertEqual(self.call("Main"), 0)

    def test_grid_sweep_sensor_reverse_ray_and_invalid_maps(self):
        self.assertEqual(self.call("MapTest"), {"tag": "Ok", "values": [0]})

    def test_edges_and_start_inside(self):
        self.assertEqual(self.call("Edges"), 0)

    def test_trigger_events(self):
        for x, dx, event in [(0, 3, 0), (0, 4, 1), (4, 1, 2), (5, 1, 3),
                             (0, 80, 4), (7, -9, 4), (4, 0, 2), (6, 0, 0)]:
            with self.subTest(x=x, dx=dx):
                self.assertEqual(self.call("Event", x, dx), event)

    def test_ray_boundaries_and_normals(self):
        for args, code, t, nx, ny in [
                ((0, 4, 2, 0), 1, 1, -1, 0), ((9, 5, -6, 0), 1, .5, 1, 0),
                ((4, 0, 0, 6), 1, .5, 0, -1), ((4, 10, 0, -8), 1, .25, 0, 1),
                ((0, 1, 4, 4), 1, .5, -1, 0), ((2, 3, 0, 0), 1, 0, 0, 0),
                ((3, 6, 1, 2), 1, 0, 0, 0), ((0, 6, 0, 1), 0, 1, 0, 0),
                ((0, 1, 1, 0), 0, 1, 0, 0), ((0, 4, 0, 0), 0, 1, 0, 0),
                ((0, 4, 2000000000, 0), -1, 0, 0, 0)]:
            with self.subTest(args=args):
                hit = self.call("Probe", *args)
                self.assertEqual((hit["code"], hit["t"], hit["nx"], hit["ny"]),
                                 (code, t, nx, ny))
                if code >= 0:
                    self.assertAlmostEqual(hit["x"], args[0] + args[2] * t)
                    self.assertAlmostEqual(hit["y"], args[1] + args[3] * t)


if __name__ == "__main__":
    unittest.main()
