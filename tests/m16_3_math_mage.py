"""Compile and test Math Mage as SUNAPP1 with isolated family profiles."""
import ctypes as c
import json
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import family
import library as lib
import math_mage as mage
import sunapp as pkg

PIN = "319842"


class MathMage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.work = Path(temp.name)
        base = ROOT / "examples/engine"
        cls.package = cls.work / "MathMage.sunapp"
        raw = pkg.build(base / "math-mage.json", base / "src/MathMage.sun")
        cls.package.write_bytes(raw)
        cls.manifest, _, code, _ = pkg.snapshot(raw)
        (cls.work / "mage.slb").write_bytes(code)

    def call(self, method, *args):
        return json.loads(sp.check_output([pkg.VM, "exec", "mage.slb", method, *map(str, args)],
                                          cwd=self.work, timeout=30))

    def test_questions(self):
        for level in range(1, 4):
            for i in [*range(8), 101, 678, 4379, 59999]:
                q = self.call("Problem", i, level)
                a, b = q["left"], q["right"]
                self.assertEqual(q["mode"], i % 4)
                self.assertGreater(b, 0)
                self.assertGreaterEqual(a, 0)
                if i % 4 == 3:
                    self.assertEqual(a % b, 0)
                self.assertEqual(q["answer"], (a+b, a-b, a*b, a//b)[i % 4])
                self.assertTrue(0 <= q["answer"] < 1000)
                self.assertLessEqual(b, ([9, 25, 99] if i % 4 < 2 else [5, 10, 12])[level-1])
        self.assertNotEqual(self.call("Problem", 0, 1), self.call("Problem", 0, 3))

    def test_input(self):
        n = -1
        for key, expected in [(8, -1), (48, 0), (49, 1), (52, 14), (52, 144), (53, 144),
                              (8, 14), (65, 14), (8, 1), (8, -1)]:
            n = self.call("Key", n, key)
            self.assertEqual(n, expected)
        for expected, typed, result in [(0, -1, 0), (0, 0, 1), (12, 12, 1), (4, 1, 2), (5, 7, 3)]:
            self.assertEqual(self.call("Check", expected, typed), result)

    def test_package(self):
        self.assertEqual(self.manifest["id"], "math-mage")
        self.assertEqual(self.manifest["permissions"], ["console.write", "fs.read", "fs.write"])
        self.assertEqual(self.manifest["assets"], {})

    def test_book(self):
        raw = b"MM\x01\x03\x02" + b"".join(n.to_bytes(3, "little")
                                              for n in (257, 3, 5, 16777215, 1, 2, 0, 0))
        book = mage.decode_book(raw)
        self.assertEqual(book[2], [(257, 1), (3, 2), (5, 0), (16777215, 0)])
        self.assertIn("3/5", mage.summary(("Mira", book)))
        for broken in (raw[:-1], raw+b"x", b"XX"+raw[2:], raw[:3]+b"\0"+raw[4:],
                       raw[:4]+b"\3"+raw[5:]):
            with self.assertRaises(ValueError):
                mage.decode_book(broken)

    def family_game(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.store = lib.Library(Path(tmp.name) / "apps")
        policy = self.store.family
        policy.setup(PIN, "Mira", 45)
        self.key = policy.read()["active"]
        self.store.install(self.package, lib.inspect(self.package), pin=PIN)
        self.game = self.store.scan()[0][0]
        policy.change(PIN, "allow", profile=self.key, game=self.game)
        self.saves = self.store.folder(self.game.identity) / "saves"
        self.saves.mkdir()
        self.scope = family.save_scope(self.key, self.game.scope)
        self.slot = [pkg.VM, "--save-root", self.saves, "--save-app", self.scope]

    def test_review(self):
        self.family_game()
        with self.assertRaises(ValueError):
            mage.report(self.store, self.game, self.key, "000000")
        book = b"MM\x01\x01\x00" + bytes(24)
        sp.run(self.slot + ["slot-create", "save:0", "29"], input=book, check=True, cwd=self.work)
        self.store.family.change(PIN, "add", profile=self.key, name="Nóra", minutes=10)
        other = self.store.family.read()["active"]
        self.assertEqual(mage.report(self.store, self.game, self.key, PIN), ("Mira", mage.decode_book(book)))
        self.assertEqual(mage.report(self.store, self.game, other, PIN), ("Nóra", None))
        self.assertEqual(self.store.family.read()["active"], other)
        with lib.life.lock(self.saves.parent / "app.lock"):
            with self.assertRaises(ValueError):
                mage.report(self.store, self.game, self.key, PIN)

    @unittest.skipUnless(os.name == "nt", "Windows host")
    def test_play(self):
        self.family_game()
        u = c.WinDLL("user32")
        u.FindWindowExW.restype = c.c_void_p
        def start():
            proc = sp.Popen([ROOT / "sunless.exe", "--allow", "console.write", "--steps", "0",
                             *self.slot[1:], "exec", "mage.slb", "Main"], cwd=self.work,
                            stdout=sp.DEVNULL)
            def cleanup():
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
            self.addCleanup(cleanup)
            end = time.monotonic()+15
            while time.monotonic() < end and proc.poll() is None:
                h = c.c_void_p()
                while True:
                    h = c.c_void_p(u.FindWindowExW(None, h, "SunlessGfxClass", None))
                    if not h.value:
                        break
                    pid = c.c_uint()
                    u.GetWindowThreadProcessId(h, c.byref(pid))
                    if pid.value == proc.pid and u.IsWindowVisible(h):
                        time.sleep(.35)
                        return proc, h
                time.sleep(.05)
            self.fail("No Math Mage window")

        def key(code):
            self.assertTrue(u.PostMessageW(h, 7, 0, 0))
            self.assertTrue(u.PostMessageW(h, 256, code, 1))
            if code == 27:
                return  # Escape closes the window on keydown.
            time.sleep(.09)
            self.assertTrue(u.PostMessageW(h, 257, code, 0xc0000001))
            time.sleep(.08)

        proc, h = start()
        key(13)  # blank is not a mistake
        key(48)
        key(13)
        key(50)
        key(8)
        for index in range(4):
            for digit in str(self.call("Problem", index, 1)["answer"]):
                key(ord(digit))
            key(13)
            time.sleep(1.45)
        key(39)
        key(84)
        key(84)
        key(27)
        self.assertEqual(proc.wait(timeout=10), 0)
        expected = (2, 2, [(1, 1), (1, 0), (1, 0), (1, 0)])
        self.assertEqual(mage.report(self.store, self.game, self.key, PIN)[1], expected)
        proc, h = start()
        for digit in str(self.call("Problem", 4, 2)["answer"]):
            key(ord(digit))
        key(13)
        key(27)
        self.assertEqual(proc.wait(timeout=10), 0)
        self.assertEqual(mage.report(self.store, self.game, self.key, PIN)[1][2][0], (2, 1))


if __name__ == "__main__":
    unittest.main(verbosity=2)
