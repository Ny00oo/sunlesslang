"""Linux: make test-m112. Windows: mingw32-make windows vm-slices.exe vm-stage.exe, then run this file."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CLI, VM, HOST = (ROOT / n for n in ("sunless.exe", "sunless-vm.exe", "vm-slices.exe"))
WINDOWS = os.name == "nt"
if not WINDOWS:
    VM = Path(os.environ.get("SUNLESS_VM", ROOT / "sunless-vm")).resolve()
    HOST = ROOT / "vm-slices"
    CLI = VM
RUNNERS = (CLI, VM) if WINDOWS else (VM,)
SOURCE = """module Slice
use std.fs as Fs
proc Count in [n:I32] read [] edit [] fx [] out I32
  do
    var i:I32 := 0
    while (lt i n) do
      set i := (add i 1)
    end
  give i
end

pub proc Main in [] read [] edit [] fx [] out I32
  do
    run total:I32 := (Count [5000] [] [])
  give (sub total 5000)
end

pub proc Grow in [] read [] edit [] fx [] out I32
  do
    var items:List<I32> := (list<I32>)
    var i:I32 := 0
    while (lt i 70000) do
      set items := (append (take items) i)
      set i := (add i 1)
    end
  give i
end

pub proc Spin in [payload:Text] read [] edit [] fx [] out I32
  do
    var i:I32 := 0
    while true do
      set i := (sub 1 i)
    end
  give i
end

pub proc Copy in [src:Text dst:Text] read [] edit [] fx [fs.read fs.write] out Result<Unit,IoError>
  do
    try b:Bytes := (Fs.ReadAll [(take src) 8388608] [] [])
    run r:Result<Unit,IoError> := (Fs.WriteAll [(take dst) (take b)] [] [])
  give (take r)
end
"""


class Slices(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.cwd = Path(tmp.name)
        (cls.cwd / "Slice.sun").write_text(SOURCE, encoding="ascii")
        if WINDOWS:
            cmd = [CLI, "build", "Slice.sun"]
        elif os.environ.get("SUNLESS_SLICE_MODULE"):
            (cls.cwd / "Slice.slb").write_bytes(Path(os.environ["SUNLESS_SLICE_MODULE"]).read_bytes())
            return
        else:
            cmd = [sys.executable, ROOT / "tools/sunlessc.py", "Slice.sun", "Slice.slb"]
        subprocess.run(cmd, cwd=cls.cwd, check=True, timeout=180)

    def call(self, *args, status=0):
        p = subprocess.run(args, cwd=self.cwd, capture_output=True, timeout=10,
                           env=dict(os.environ, SUNLESS_PROFILE="json-v2"))
        self.assertEqual(p.returncode, status, (args, p.stderr[:800]))
        reports = [json.loads(line) for line in p.stderr.splitlines() if line.startswith(b"{")]
        for report in reports:
            self.assertEqual(report["memory"]["live_bytes"], 0)
        return p.stdout, reports

    def test_suspend_cancel_restart(self):
        normal, (baseline,) = self.call(VM, "exec", "Slice.slb", "Main")
        self.assertGreater(baseline["instructions"], 4096)
        for size in (1, 7, 4096):
            output, (cancel, nested, done) = self.call(HOST, "Slice.slb", str(size))
            self.assertEqual(cancel["failure"]["code"], "SL-R006")
            self.assertEqual(cancel["instructions"], 36)
            self.assertGreater(cancel["memory"]["allocations"], 0)
            self.assertEqual(nested["failure"]["code"], "SL-R006")
            self.assertEqual([f["function"] for f in nested["failure"]["frames"]],
                             ["Count", "Main"])
            self.assertEqual(output, normal)
            for key in ("instructions", "calls", "max_depth", "functions", "failure", "status"):
                self.assertEqual(done[key], baseline[key])

    def test_budget_and_depth(self):
        cases = [(VM, ("exec", "Slice.slb", "Main"))]
        if WINDOWS:
            cases.append((CLI, ("run", "Slice.sun")))
        for exe, cmd in cases:
            _, (ok,) = self.call(exe, "--max-frames", "2", *cmd)
            self.assertEqual(ok["max_depth"], 2)
            _, (limited,) = self.call(exe, "--max-frames", "1", *cmd, status=4)
            self.assertEqual(limited["failure"]["code"], "SL-R004")
            for n in (4095, 4096, 4097, ok["instructions"] - 1):
                _, (failed,) = self.call(exe, "--steps", str(n), *cmd, status=4)
                self.assertEqual(failed["instructions"], n)
                self.assertEqual(failed["failure"]["code"], "SL-R003")
            self.call(exe, "--steps", str(ok["instructions"]), *cmd)

    def test_heap(self):
        for exe in RUNNERS:
            cmd = ("exec", "Slice.slb", "Grow")
            _, (failed,) = self.call(exe, "--steps", "0", "--heap-mib", "1", *cmd, status=4)
            self.assertEqual(failed["failure"]["code"], "SL-R005")
            self.assertLessEqual(failed["memory"]["peak_bytes"], 1024**2)
            result, _ = self.call(exe, "--heap-mib", "32", "--steps", "0", *cmd)
            self.assertEqual(result.strip(), b"70000")
        if WINDOWS:
            self.call(CLI, "--heap-mib", "1", "run", "Slice.sun")

    def test_timeout(self):
        for exe in RUNNERS:
            _, (failed,) = self.call(exe, "--steps", "0", "--timeout-ms", "40",
                                     "exec", "Slice.slb", "Spin", "payload", status=4)
            self.assertEqual(failed["failure"]["code"], "SL-R007")
            self.assertEqual(failed["instructions"] % 4096, 0)
            self.assertEqual(failed["failure"]["frames"][0]["function"], "Spin")

    def test_native_budgets(self):
        data = bytes(range(256)) * 512 + b"!"
        (self.cwd / "data").mkdir()
        (self.cwd / "data/src.bin").write_bytes(data)
        sink = self.cwd / "sink"
        sink.mkdir()
        args = ("--steps", "0", "--allow-read", "data", "--allow-write", "sink",
                "exec", "Slice.slb", "Copy", "src.bin", "out.bin")
        for exe in RUNNERS:
            for flag, limit, code in (("--native-calls", 1, "SL-R009"),
                                      ("--io-bytes", 1, "SL-R010"),
                                      ("--io-bytes", len(data)+65536, "SL-R010")):
                _, (failed,) = self.call(exe, flag, str(limit), *args, status=4)
                self.assertEqual(failed["failure"]["code"], code)
                self.assertEqual(list(sink.iterdir()), [])
            self.call(exe, "--native-calls", "2", "--io-bytes", str(len(data)*2), *args)
            self.assertEqual((sink / "out.bin").read_bytes(), data)
            (sink / "out.bin").unlink()

    @unittest.skipUnless(WINDOWS, "Windows host")
    def test_isolated_process(self):
        for exe in RUNNERS:
            cmd = ("exec", "Slice.slb", "Main")
            baseline, _ = self.call(exe, *cmd)
            result, (done,) = self.call(exe, "--isolate-ms", "5000", *cmd)
            self.assertEqual(result, baseline)
            self.assertIsNone(done["failure"])
            spin = ("--steps", "0", "exec", "Slice.slb", "Spin", 'arg "x" \\')
            _, (failed,) = self.call(exe, "--isolate-ms", "5000", "--timeout-ms", "30",
                                     *spin, status=4)
            self.assertEqual(failed["failure"]["code"], "SL-R007")
            p = subprocess.run([exe, "--isolate-ms", "150", *spin], cwd=self.cwd,
                               capture_output=True, timeout=5)
            self.assertEqual(p.returncode, 4, p.stderr)
            self.assertIn(b"SL-R011", p.stderr)
            for value in ("0", "-1", "4294967295", "1x"):
                self.call(exe, "--isolate-ms", value, *cmd, status=2)
            self.call(exe, "--isolate-ms", "10", "--isolate-ms", "2", *cmd, status=2)
        self.call(CLI, "--isolate-ms", "5000", "run", "Slice.sun")

    @unittest.skipUnless(WINDOWS, "Windows host")
    def test_killed_writer(self):
        src, dst = self.cwd / "source", self.cwd / "target"
        src.mkdir()
        dst.mkdir()
        data = bytes(range(256)) * 600
        (src / "in.bin").write_bytes(data)
        other = dst / (".sl-" + "0" * 32)
        other.write_bytes(b"keep")
        cmd = ("--allow-read", src.name, "--allow-write", dst.name,
               "exec", "Slice.slb", "Copy", "in.bin", "saved.bin")
        p = subprocess.run([ROOT / "vm-stage.exe", "--isolate-ms", "1200", *cmd],
                           cwd=self.cwd, capture_output=True, timeout=8)
        self.assertEqual(p.returncode, 4, p.stderr)
        self.assertIn(b"staged chunk", p.stderr)
        self.assertIn(b"SL-R011", p.stderr)
        self.assertEqual(list(dst.iterdir()), [other])
        self.assertEqual(other.read_bytes(), b"keep")
        self.call(VM, "--isolate-ms", "5000", *cmd)
        self.assertEqual((dst / "saved.bin").read_bytes(), data)
        self.assertEqual(len(list(dst.iterdir())), 2)
        # One chunk reaches publication. Kill before closing the staging handle.
        (src / "small.bin").write_bytes(data[:4096])
        p = subprocess.run([ROOT / "vm-stage.exe", "--isolate-ms", "1200",
                            *cmd[:-2], "small.bin", "committed.bin"],
                           cwd=self.cwd, capture_output=True, timeout=8)
        self.assertEqual(p.returncode, 4, p.stderr)
        self.assertRegex(p.stderr, rb"published (link|rename)")
        self.assertIn(b"SL-R011", p.stderr)
        self.assertEqual((dst / "committed.bin").read_bytes(), data[:4096])
        self.assertEqual((dst / "saved.bin").read_bytes(), data)
        self.assertEqual(other.read_bytes(), b"keep")
        self.assertEqual(len(list(dst.iterdir())), 3)

    def kill_at(self, marker, *args, **env):
        p = subprocess.run([ROOT / "vm-stage.exe", "--isolate-ms", "1200", *args],
                           cwd=self.cwd, capture_output=True, timeout=8,
                           env=dict(os.environ, **env))
        self.assertEqual(p.returncode, 4, p.stderr)
        self.assertIn(marker, p.stderr)
        self.assertIn(b"SL-R011", p.stderr)

    @unittest.skipUnless(WINDOWS, "Windows host")
    def test_rename_only_volume(self):
        src, dst = self.cwd / "ren-src", self.cwd / "ren-dst"
        src.mkdir()
        dst.mkdir()
        data = bytes(range(256)) * 300
        (src / "in.bin").write_bytes(data)
        cmd = ("--allow-read", src.name, "--allow-write", dst.name,
               "exec", "Slice.slb", "Copy", "in.bin", "saved.bin")
        self.kill_at(b"staged chunk", *cmd, SUNLESS_TEST_RENAME="1")
        self.assertEqual(list(dst.iterdir()), [])
        (src / "in.bin").write_bytes(data[:4096])
        if os.environ.get("SUNLESS_TEST_FAT"):
            # Only on a real FAT32/exFAT test volume. The staged name has
            # already moved, but termination must still roll back publication.
            self.kill_at(b"rename pending", *cmd, SUNLESS_TEST_PRECOMMIT="1")
            self.assertEqual(list(dst.iterdir()), [])
        self.kill_at(b"published rename", *cmd, SUNLESS_TEST_RENAME="1")
        target = dst / "saved.bin"
        self.assertEqual(target.read_bytes(), data[:4096])
        (src / "in.bin").write_bytes(b"replacement")
        p = subprocess.run([ROOT / "vm-stage.exe", *cmd], cwd=self.cwd,
                           env=dict(os.environ, SUNLESS_TEST_RENAME="1", SUNLESS_TEST_CONTINUE="1"),
                           capture_output=True, timeout=5)
        self.assertIn(b"Err", p.stdout)
        self.assertEqual(target.read_bytes(), data[:4096])
        self.assertEqual(list(dst.iterdir()), [target])
        success = subprocess.run([ROOT / "vm-stage.exe", *cmd[:-1], "fresh.bin"], cwd=self.cwd,
                                 env=dict(os.environ, SUNLESS_TEST_RENAME="1", SUNLESS_TEST_CONTINUE="1"),
                                 capture_output=True, timeout=5, check=True)
        self.assertIn(b"Ok", success.stdout)
        self.assertEqual((dst / "fresh.bin").read_bytes(), b"replacement")

    @unittest.skipUnless(WINDOWS, "Windows host")
    def test_score_shutdown(self):
        src = ROOT / "examples/engine2d/ShooterDemo.sun"
        for name in (src.name, "Sound.sun", "Particles.sun"):
            (self.cwd / name).write_bytes((src.parent / name).read_bytes())
        subprocess.run([CLI, "build", src.name, "-o", "Scores.slb"], cwd=self.cwd,
                       check=True, timeout=90)
        root = self.cwd / "journal"
        save = root / "save"
        save.mkdir(parents=True)
        path = save / "highscore.dat"
        cmd = ("--allow-read", "journal", "--allow-write", "journal/save",
               "exec", "Scores.slb", "CheckScores")
        self.call(VM, *cmd)
        first = path.read_bytes()
        self.assertEqual(len(first), 48)
        self.call(VM, *cmd)
        second = path.read_bytes()
        self.assertEqual(len(second), 72)
        self.assertTrue(second.startswith(first))
        for phase in ("before", "written", "flushed"):
            path.write_bytes(first)
            self.kill_at(b"score " + phase.encode(), *cmd, SUNLESS_TEST_SCORE=phase)
            self.assertEqual(path.read_bytes(), first if phase == "before" else second)
            result, _ = self.call(VM, *cmd)
            self.assertEqual(result.strip(), b"0")
            self.assertEqual(path.read_bytes(), second)
        partial = second[:-7]
        path.write_bytes(partial)
        result, _ = self.call(VM, *cmd)
        self.assertEqual(result.strip(), b"2")
        self.assertEqual(path.read_bytes(), partial)
        self.assertEqual(list(save.iterdir()), [path])

    @unittest.skipUnless(WINDOWS, "Windows host")
    def test_blocked_output(self):
        # Leave stdout unread until the supervisor exits. The Windows pipe fills
        # well before the loop finishes. A VM timer alone cannot unblock WriteFile.
        source = """module Pipe
use std.console as Console
pub proc Main in [] read [] edit [] fx [console.write] out Result<Unit,IoError>
  do
    var i:I32 := 0
    while (lt i 100000) do
      try item:Unit := (Console.Write ["abcdefghijklmnopqrstuvwxyz0123456789"] [] [])
      set i := (add i 1)
    end
    run status:Result<Unit,IoError> := (Console.Write ["done"] [] [])
  give status
end
"""
        (self.cwd / "Pipe.sun").write_text(source, encoding="ascii")
        self.call(CLI, "build", "Pipe.sun")
        with subprocess.Popen([VM, "--isolate-ms", "1000", "--steps", "0",
                               "--allow", "console.write", "exec", "Pipe.slb", "Main"],
                              cwd=self.cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE) as p:
            try:
                status = p.wait(timeout=6)
            finally:
                if p.poll() is None:
                    p.kill()
                output, err = p.communicate(timeout=3)
            self.assertEqual(status, 4, err)
            self.assertIn(b"SL-R011", err)
            self.assertTrue(output.startswith(b"abcdefghijklmnopqrstuvwxyz"))
            self.assertNotIn(b"done", output)

    @unittest.skipUnless(WINDOWS, "Windows host")
    def test_isolated_grants(self):
        src = self.cwd / "input folder"
        dst = self.cwd / "output folder"
        src.mkdir()
        dst.mkdir()
        data = bytes(range(256)) * 300
        (src / "in.bin").write_bytes(data)
        cmd = ("exec", "Slice.slb", "Copy", "in.bin", "out.bin")
        opts = (VM, "--isolate-ms", "5000", "--allow-read", src.name)
        denied = subprocess.run([*opts, *cmd], cwd=self.cwd, capture_output=True, timeout=8)
        self.assertNotEqual(denied.returncode, 0)
        self.assertEqual(list(dst.iterdir()), [])
        self.call(*opts, "--allow-write", dst.name, *cmd)
        self.assertEqual((dst / "out.bin").read_bytes(), data)

    @unittest.skipUnless(WINDOWS, "Windows host")
    def test_native_wait(self):
        (self.cwd / "Frame.sun").write_bytes((ROOT / "demos/gdi/Frame.sun").read_bytes())
        self.call(CLI, "build", "Frame.sun")
        _, (failed,) = self.call(CLI, "--timeout-ms", "30", "--allow", "console.write",
                                 "exec", "Frame.slb", "Main", status=4)
        self.assertEqual(failed["failure"]["code"], "SL-R007")

    def test_invalid_options(self):
        for opt in ("--native-calls", "--io-bytes", "--timeout-ms", "--max-frames", "--heap-mib"):
            for value in ("0", "-1", "+1", "1x", str(2**64)):
                self.call(CLI, opt, value, "exec", "Slice.slb", "Main", status=2)
            self.call(CLI, opt, "2", opt, "1", "run", "Slice.sun", status=2)
            self.call(VM, opt, "2", "verify", "Slice.slb", status=2)
        self.call(CLI, "--heap-mib", "33", "run", "Slice.sun", status=2)
        self.call(CLI, "--max-frames", "129", "run", "Slice.sun", status=2)


if __name__ == "__main__":
    unittest.main(verbosity=2)
