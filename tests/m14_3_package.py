"""SUNAPP1 round trips, VM checks and rejection tests."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import sunapp as app
from sunlessc import compile_module


class Packages(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.base = Path(temp.name)
        cls.src = ROOT / "examples/hello/src/App.sun"
        compile_module(cls.src, cls.base / "hello.slb", None, app.VM, ROOT / "compiler_sun/driver.slb")

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.config = self.root / "app.json"
        self.path = self.root / "app.sunapp"
        self.code = self.root / "main.slb"
        shutil.copyfile(self.base / "hello.slb", self.code)
        (self.root / "assets").mkdir()
        (self.root / "assets/LICENSE").write_bytes(b"test asset")
        shutil.copyfile(ROOT / "docs/roadmap/widget-app.json", self.config)
        self.m = app.decode(self.config.read_bytes())

    def call(self, *args, ok=True):
        proc = subprocess.run([sys.executable, ROOT / "tools/sunapp.py", *args],
                              cwd=self.root, capture_output=True, timeout=180)
        self.assertEqual(proc.returncode, 0 if ok else 1, proc.stderr)
        self.assertNotIn(b"Traceback", proc.stderr)
        return proc.stdout

    def test_roundtrip(self):
        output = self.call("pack", self.config, self.path)
        raw = self.path.read_bytes()
        expected = hashlib.sha256(raw).hexdigest()
        self.assertEqual(output, self.call("verify", self.path, "--expect-sha256", expected))
        self.call("verify", self.path, "--expect-sha256", "0"*64, ok=False)
        m = json.loads(self.call("inspect", self.path))
        self.assertEqual(m["assets"]["LICENSE"]["data"], app.describe(b"test asset"))
        self.assertEqual(m["bytecode"], app.describe(self.code.read_bytes()))
        self.assertEqual(m["title"], self.m["title"])
        self.assertNotIn(b"Sunless Engine", output)

    def test_reproducible(self):
        raw = app.build(self.config)
        self.config.write_bytes(app.encode(self.m))
        self.assertEqual(raw, app.build(self.config))
        self.call("pack", self.config, self.path, "--source", self.src)
        self.assertEqual(raw, self.path.read_bytes())

    def test_no_overwrite(self):
        self.path.write_bytes(b"old")
        self.call("pack", self.config, self.path, ok=False)
        self.assertEqual(self.path.read_bytes(), b"old")

    def test_bad_manifest(self):
        for key, bad in [("format", True), ("format", 2), ("api", "9.0.0"), ("id", "../evil"),
                         ("version", "1.01.0"), ("author", ""), ("license", " "),
                         ("entry", "Other"), ("unknown", 1), ("permissions", ["net"]),
                         ("permissions", ["fs.read", "fs.read"])]:
            with self.subTest(key=key, bad=bad), self.assertRaises(ValueError):
                app.validate({**self.m, key: bad}, False)
        with self.assertRaises(ValueError):
            app.decode(b'{"id":"a","id":"b"}')

    def test_limits(self):
        for key, maximum in app.LIMITS.items():
            for n in (False, 0, -1, 1.5, maximum + 1):
                with self.subTest(key=key, n=n), self.assertRaises(ValueError):
                    app.validate({**self.m, "limits": {**self.m["limits"], key: n}}, False)

    def test_paths(self):
        item = self.m["assets"]["LICENSE"]
        for names in [("../a",), ("a//b",), ("z.",), ("NUL.txt",), ("a:b",), ("A", "a"),
                      ("a", "a/b"), ("a/b", "A/c"), ("/a",), ("a\\b",)]:
            with self.subTest(names=names), self.assertRaises(ValueError):
                app.validate({**self.m, "assets": dict.fromkeys(names, item)}, False)

    def test_missing_asset(self):
        (self.root / "assets/LICENSE").unlink()
        self.call("pack", self.config, self.path, ok=False)
        self.assertFalse(self.path.exists())

    def test_permissions(self):
        for perms in ([], ["console.write", "fs.read"]):
            self.config.write_bytes(app.encode({**self.m, "permissions": perms}))
            with self.assertRaisesRegex(ValueError, "Main effects"):
                app.build(self.config)

    def test_entry(self):
        with self.assertRaises(ValueError):
            app.check_main((ROOT / "compiler_sun/driver.slb").read_bytes(), self.m)
        with self.assertRaises(ValueError):
            app.check_main(b"SLB4", self.m)

    def test_corruption(self):
        raw = app.build(self.config)
        for i in (0, 9, 20, -35, -1):
            bad = bytearray(raw)
            bad[i] ^= 1
            self.path.write_bytes(bad)
            with self.assertRaises(ValueError):
                app.verify(self.path)
        for bad in (b"", raw[:-1], raw + b"x"):
            self.path.write_bytes(bad)
            with self.assertRaises(ValueError):
                app.verify(self.path)

    def test_resealed(self):
        raw = app.build(self.config)
        _, size = app.HEADER.unpack_from(raw)
        start = app.HEADER.size + size
        manifest = raw[app.HEADER.size:start]
        m = app.decode(manifest)
        payload = raw[start:-32]

        def reject(meta, data):
            body = app.HEADER.pack(app.MAGIC, len(meta)) + meta + data
            self.path.write_bytes(body + hashlib.sha256(body).digest())
            with self.assertRaises(ValueError):
                app.verify(self.path)

        reject(manifest, payload + b"x")
        reject(manifest, payload[:-1] + b"!")
        reject(manifest + b" ", payload)
        reject(app.encode({**m, "permissions": []}), payload)
        reject(app.encode({**m, "format": 99}), payload)
        fake = b"SLB4"
        reject(app.encode({**m, "bytecode": app.describe(fake)}), fake + b"test asset")


if __name__ == "__main__":
    unittest.main()
