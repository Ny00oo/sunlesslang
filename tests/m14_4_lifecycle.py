"""Run lifecycle commands as separate processes against private temporary stores."""
import json
from pathlib import Path
import subprocess as sp
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import sunapp as pkg
import lifecycle
from sunlessc import compile_module

LOOP = """module Loop
pub proc Main in [] read [] edit [] fx [] out I32
  do
    var i:I32 := 0
    while true do set i := (rem (add i 1) 100) end
  give 0
end
"""
COPY = """module Copy
use std.fs as Fs
pub proc Main in [] read [] edit [] fx [fs.read fs.write] out Result<Unit,IoError>
  do
    try buf:Bytes := (Fs.ReadAll ["data.bin" 32] [] [])
    run saved:Result<Unit,IoError> := (Fs.WriteAll ["save:0" (take buf)] [] [])
  give saved
end
"""


class StateSnapshot(unittest.TestCase):
    def test_replace_between_stat_and_open(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            path = folder / "state"
            lifecycle.report(folder, "a" * 32, "running")
            previous = path.lstat()
            lifecycle.report(folder, "a" * 32, "suspended", "b" * 32)
            with patch.object(Path, "lstat", side_effect=[previous, path.lstat()]):
                state = lifecycle.read_state(folder)
            self.assertEqual(state["state"], "suspended")
            self.assertEqual(state["ack"], "b" * 32)
            path.write_bytes(b" " * 513)
            with self.assertRaisesRegex(ValueError, "file size limit"):
                lifecycle.read_state(folder)


class Lifecycle(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.base = Path(temp.name)
        for name, source in [("Loop", LOOP), ("Copy", COPY),
                             ("Restore", COPY.replace("Copy", "Restore").replace("data.bin", "save:0")
                              .replace('WriteAll ["save:0"', 'WriteAll ["save:1"'))]:
            path = cls.base / (name + ".sun")
            path.write_text(source)
            compile_module(path, path.with_suffix(".slb"), None, pkg.VM, ROOT / "compiler_sun/driver.slb")

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.home = self.root / "home"
        self.path = self.root / "test.sunapp"
        self.m = pkg.decode((ROOT / "docs/roadmap/widget-app.json").read_bytes())
        self.m.update(id="probe", assets={}, permissions=[])
        self.m["limits"].update(steps=2**60, timeout_ms=120000)
        self.record = self.home / "app-probe/installed"
        self.grants = ["--grant", "fs.read", "--grant", "fs.write"]

    def pack(self, name="Loop", version="1.0.0"):
        self.m["version"] = version
        if name != "Loop":
            self.m["permissions"] = ["fs.read", "fs.write"]
            self.m["assets"] = {"data.bin": {"license": "MIT", "author": "Test"}}
            (self.root / "assets").mkdir(exist_ok=True)
            (self.root / "assets/data.bin").write_bytes(b"persist")
        (self.root / "main.slb").write_bytes((self.base / (name + ".slb")).read_bytes())
        cfg = self.root / "app.json"
        cfg.write_bytes(pkg.encode(self.m))
        self.path.write_bytes(pkg.build(cfg))

    def cmd(self, op, *args):
        return [sys.executable, ROOT / "tools/sunapp.py", op, "--home", self.home, *args]

    def call(self, op, *args, ok=True):
        result = sp.run(self.cmd(op, *args), cwd=self.root, capture_output=True, timeout=60)
        self.assertEqual(result.returncode == 0, ok, (op, result.stderr))
        self.assertNotIn(b"Traceback", result.stderr)
        return result.stdout.strip()

    def install(self):
        self.call("install", self.path)

    def running(self):
        self.pack()
        self.install()
        child = sp.Popen(self.cmd("launch", "probe"), cwd=self.root, stdout=sp.DEVNULL)
        def cleanup():
            if child.poll() is None:
                child.kill()
                child.wait()
        self.addCleanup(cleanup)
        until = time.monotonic() + 30
        while self.call("status", "probe") != b"running":
            self.assertIsNone(child.poll())
            self.assertLess(time.monotonic(), until)
            time.sleep(.05)
        return child

    def test_status_does_not_take_launch_lock(self):
        self.pack()
        self.install()
        with lifecycle.lock(self.record.parent / "app.lock") as owned:
            self.assertTrue(owned)
            self.assertEqual(self.call("status", "probe"), b"stopped")

    def test_control(self):
        child = self.running()
        self.call("resume", "probe", ok=False)
        self.assertEqual(self.call("suspend", "probe"), b"suspended")
        self.call("suspend", "probe", ok=False)
        self.assertEqual(self.call("status", "probe"), b"suspended")
        self.call("launch", "probe", ok=False)
        self.call("remove", "probe", ok=False)
        self.call("update", "probe", self.path, ok=False)
        self.assertEqual(self.call("resume", "probe"), b"running")
        self.assertEqual(self.call("stop", "probe"), b"stopped")
        self.assertEqual(child.wait(timeout=10), 0)
        self.assertEqual(self.call("status", "probe"), b"stopped")
        self.call("resume", "probe", ok=False)

    def test_stop_suspended(self):
        child = self.running()
        self.call("suspend", "probe")
        self.call("stop", "probe")
        self.assertEqual(child.wait(timeout=10), 0)

    def test_update(self):
        self.pack()
        self.call("install", self.path, "--expect-sha256", "0"*64, ok=False)
        self.install()
        self.call("install", self.path, ok=False)
        old = self.record.read_bytes()
        self.call("update", "probe", self.path, ok=False)
        self.pack(version="0.9.9")
        self.call("update", "probe", self.path, ok=False)
        self.pack(version="1.10.0")
        self.call("update", "other", self.path, ok=False)
        good = self.path.read_bytes()
        self.path.write_bytes(good[:-1])
        self.call("update", "probe", self.path, ok=False)
        self.assertEqual(self.record.read_bytes(), old)
        self.path.write_bytes(good)
        self.call("update", "probe", self.path)
        self.assertEqual(json.loads(self.call("list"))["version"], "1.10.0")

    def test_assets_and_saves(self):
        self.pack("Copy")
        self.install()
        self.call("launch", "probe", ok=False)
        self.call("launch", "probe", *self.grants, "--grant", "console.write", ok=False)
        self.path.unlink()
        self.call("launch", "probe", *self.grants)
        self.pack("Restore", "2.0.0")
        self.call("update", "probe", self.path)
        self.call("launch", "probe", *self.grants)
        saved = list((self.record.parent / "saves").glob("*/1a"))
        self.assertEqual(len(saved), 1)
        self.assertTrue(saved[0].read_bytes().endswith(b"persist"))
        self.call("remove", "probe")
        self.assertFalse(self.record.exists())
        self.assertTrue(saved[0].exists())
        self.assertEqual(self.call("status", "probe"), b"absent")
        self.assertFalse(self.call("list"))
        self.install()
        self.call("launch", "probe", *self.grants, ok=False)

    def test_budget(self):
        self.m["limits"]["steps"] = 100
        self.pack()
        self.install()
        self.call("launch", "probe", ok=False)
        self.assertEqual(self.call("status", "probe"), b"stopped")

    def test_timeout(self):
        self.m["limits"]["timeout_ms"] = 100
        self.pack()
        self.install()
        self.call("launch", "probe", ok=False)

    def test_tamper(self):
        self.pack()
        self.install()
        self.record.write_bytes(self.record.read_bytes()[:-5])
        self.call("launch", "probe", ok=False)
        self.call("remove", "probe")
        self.call("launch", "probe", ok=False)

    def test_invalid_id(self):
        self.call("remove", "../probe", ok=False)
        self.call("launch", "missing", ok=False)


if __name__ == "__main__":
    unittest.main()
