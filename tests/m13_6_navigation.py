"""Exercise the actual SLB4 A* navigation against breadth-first search."""
from collections import deque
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


class Navigation(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = tmp.name
        for source in SRC.glob("*.sun"):
            shutil.copyfile(source, Path(tmp.name) / source.name)
        subprocess.run([CLI, "build", "NavigationDemo.sun", *(["-o"] if WIN else []),
                        "nav.slb"], cwd=cls.folder, check=True, timeout=240)
        subprocess.run([VM, "verify", "nav.slb"], cwd=cls.folder, check=True)

    def call(self, entry, *args):
        permissions = ["--allow-read", self.folder] if entry == "Probe" else []
        raw = subprocess.check_output([VM, "--steps", "10000000", *permissions, "exec",
                                       "nav.slb", entry, *map(str, args)], cwd=self.folder, timeout=90)
        result = json.loads(raw)
        self.assertEqual(result["tag"], "Ok")
        return result["values"][0]

    def search(self, cells, w, h, start, goal, budget=1024, repeat=False):
        (Path(self.folder) / "grid.bin").write_bytes(bytes(cells))
        code, count, *path = self.call("Probe", w, h, start, goal, budget, str(repeat).lower())
        return code - 2, count, path

    def test_examples(self):
        for entry in ("Main", "Replan"):
            self.assertEqual(self.call(entry), 0)

    def test_budget_and_tie_break(self):
        args = ([0]*9, 3, 3, 0, 8)
        self.assertEqual(self.search(*args, 0), (0, 0, []))
        self.assertEqual(self.search(*args, 4), (0, 4, []))
        for budget in (1, 2, 5, 18446744073709551615):
            self.assertEqual(self.search(*args, budget, True), (1, 5, [0, 1, 2, 5, 8]))

    def test_invalid_and_blocked(self):
        for args in [([0], 0, 1, 0, 0), ([0], 2, 1, 0, 0), ([0], 1, 1, 1, 0),
                     ([0], 1, 1, 0, 18446744073709551615), ([0], 18446744073709551615, 2, 0, 0)]:
            self.assertEqual(self.search(*args), (-1, 0, []))
        for start, goal in [(0, 1), (1, 0), (1, 1)]:
            self.assertEqual(self.search([0, 1], 2, 1, start, goal), (-2, 0, []))
        self.assertEqual(self.search([2], 1, 1, 0, 0, 0), (1, 0, [0]))

    def test_full_size(self):
        grid = bytearray(1024)
        code, count, path = self.search(grid, 32, 32, 0, 1023, 1, True)
        self.assertEqual((code, count, len(path), path[-1]), (1, 63, 63, 1023))
        grid[1022] = grid[991] = 1
        self.assertEqual(self.search(grid, 32, 32, 0, 1023, 8, True), (2, 1021, []))

    def test_reference(self):
        rng = random.Random(136)
        for i in range(32):
            w, h = rng.randint(2, 10), rng.randint(2, 10)
            cells = bytearray(int(rng.random() < .31) for _ in range(w*h))
            a, b = rng.sample(range(w*h), 2)
            cells[a] = cells[b] = 0
            dist, queue = {a: 0}, deque([a])
            while queue:
                current = queue.popleft()
                x, y = current % w, current // w
                for u, v in ((x+1, y), (x-1, y), (x, y+1), (x, y-1)):
                    at = v*w + u
                    if 0 <= u < w and 0 <= v < h and not cells[at] and at not in dist:
                        dist[at] = dist[current] + 1
                        queue.append(at)
            args = (cells, w, h, a, b)
            result = self.search(*args)
            self.assertEqual(result, self.search(*args, 1+i%5, True))
            code, count, path = result
            self.assertLessEqual(count, len(dist))
            if b not in dist:
                self.assertEqual(result, (2, len(dist), []))
                continue
            self.assertEqual((code, path[0], path[-1], len(path)), (1, a, b, dist[b]+1))
            for u, v in zip(path, path[1:]):
                self.assertEqual(abs(u%w-v%w) + abs(u//w-v//w), 1)
                self.assertEqual(cells[v], 0)


if __name__ == "__main__":
    unittest.main()
