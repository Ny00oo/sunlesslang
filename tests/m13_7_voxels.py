"""Check the SLB4 voxel mesh against independent unit faces."""
import json
import random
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


class Voxel(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = tmp.name
        for source in SRC.glob("*.sun"):
            shutil.copyfile(source, Path(tmp.name) / source.name)
        subprocess.run([CLI, "build", "VoxelDemo.sun", *(["-o"] if WIN else []),
                        "voxel.slb"], cwd=cls.folder, check=True, timeout=240)
        subprocess.run([VM, "verify", "voxel.slb"], cwd=cls.folder, check=True)

    def call(self, entry, *args, allow=True):
        flags = ["--allow-read", self.folder] if entry == "Inspect" else [
            "--save-root", self.folder, "--save-app", "voxel"]
        result = subprocess.run([VM, "--steps", "5000000", *(flags if allow else []),
                                 "exec", "voxel.slb", entry, *map(str, args)],
                                cwd=self.folder, capture_output=True, timeout=60)
        if not allow:
            return result.returncode != 0 or json.loads(result.stdout)["tag"] == "Err"
        self.assertEqual(result.returncode, 0, result.stderr)
        return json.loads(result.stdout)

    def write(self, cells):
        h = 1
        for m in cells:
            h = (h * 257 + m) % 65521
        data = b"VX\x01" + bytes(cells) + h.to_bytes(2, "little")
        (Path(self.folder) / "world.bin").write_bytes(data)
        return data

    def mesh(self, idx, greedy=True, entry="Inspect"):
        result = self.call(entry, idx, str(greedy).lower())
        self.assertEqual(result["tag"], "Ok")
        return result["values"][0]

    def check_faces(self, cells, ids, greedy=True):
        self.write(cells)
        expected = set()
        for i, m in enumerate(cells):
            xyz = [i % 8, i // 8 % 8, i // 64]
            if not m or sum((n // 4) << a for a, n in enumerate(xyz)) not in ids:
                continue
            for axis, stride in enumerate((1, 8, 64)):
                p, u, v = xyz[axis:] + xyz[:axis]
                for sign in (-1, 1):
                    if not 0 <= p + sign < 8 or not cells[i + sign * stride]:
                        expected.add((axis, sign > 0, p + (sign > 0), u, v, m))
        count = 0
        for idx in ids:
            for q in self.mesh(idx, greedy):
                count += 1
                w, h = q["width"], q["height"]
                self.assertTrue(1 <= w <= 4 and 1 <= h <= 4)
                if not greedy:
                    self.assertEqual(w * h, 1)
                for u in range(q["u"], q["u"] + w):
                    for v in range(q["v"], q["v"] + h):
                        expected.remove((q["axis"], q["positive"], q["plane"], u, v, q["material"]))
        self.assertFalse(expected)
        return count

    def test_edit(self):
        self.assertEqual(self.call("Main"), 0)

    def test_solid(self):
        cells = [int(i % 8 < 4 and i // 8 % 8 < 4 and i < 256) for i in range(512)]
        self.assertEqual(self.check_faces(cells, [0], False), 96)
        self.assertEqual(self.check_faces(cells, [0]), 6)
        self.assertEqual(self.check_faces([255] * 512, range(8)), 24)
        self.assertEqual(self.mesh(8), [])

    def test_material(self):
        self.assertEqual(self.check_faces([1, 2] + [0] * 510, [0]), 10)
        self.assertEqual(self.check_faces([1, 1] + [0] * 510, [0]), 6)

    def test_mixed(self):
        rng = random.Random(137)
        cells = rng.choices([0, 0, 1, 2, 255], k=512)
        self.check_faces(cells, range(8))
        self.assertEqual(self.mesh(4), self.mesh(4))

    def test_corrupt(self):
        data = self.write([0] * 512)
        for bad in (data[:-1], data + b"x", b"XX" + data[2:], b"VX\x02" + data[3:],
                    data[:3] + b"x" + data[4:], data[:-1] + bytes([data[-1] ^ 1])):
            (Path(self.folder) / "world.bin").write_bytes(bad)
            self.assertEqual(self.call("Inspect", 0, "true"), {"tag": "Err", "values": [{"code": 34}]})

    def test_save(self):
        self.assertTrue(self.call("Store", 1, allow=False))
        for m in (1, 255, 0):
            self.assertEqual(self.call("Store", m)["tag"], "Ok")
            self.write([m] * 512)
            self.assertEqual(self.mesh(7, entry="Probe"), self.mesh(7))
        self.assertTrue(self.call("Probe", 7, "true", allow=False))


if __name__ == "__main__":
    unittest.main()
