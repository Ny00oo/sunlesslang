"""M16.5: opt-in growth, diagnostics and isolation of managed runs."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
WIN = os.name == "nt"
CLI = ROOT / ("sunless.exe" if WIN else "sunless")
VM = Path(os.environ.get("SUNLESS_TEST_VM", ROOT / ("sunless-vm.exe" if WIN else "sunless-vm"))).resolve()
FLAG = "--vm-unlimited"
SOURCE = """module Expand
pub op Deep in [n:I32 base:I32] read [] edit [] fx [] out I32
  give (if (eq n 0) (div 1 base) (add 1 (Deep (sub n 1) base)))
end

pub proc Grow in [] read [] edit [] fx [] out I32
  do
    var items:List<I32> := (list<I32>)
    var i:I32 := 0
    while (lt i 2100000) do
      set items := (append (take items) i)
      set i := (add i 1)
    end
  give i
end

pub proc Main in [] read [] edit [] fx [] out I32
  do
    var i:I32 := 0
    while (lt i 250000) do
      set i := (add i 1)
    end
  give (sub (Deep 550 1) 551)
end
"""


class Unlimited(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.cwd = Path(tmp.name)
        (cls.cwd / "Expand.sun").write_text(SOURCE, encoding="ascii")
        subprocess.run([CLI, "build", "Expand.sun", *([] if WIN else ["Expand.slb"])],
                       cwd=cls.cwd, check=True, timeout=120)

    def call(self, *args, status=0, exe=VM):
        result = subprocess.run([exe, *args], cwd=self.cwd, capture_output=True, timeout=90,
                                env=dict(os.environ, SUNLESS_PROFILE="json-v2"))
        self.assertEqual(result.returncode, status, result.stderr[-500:])
        return result

    def test_run(self):
        run = ["run", "Expand.sun"] + ([] if WIN else ["Main"])
        self.assertIn(b"SL-R003", self.call(*run, exe=CLI, status=4).stderr)
        self.assertIn(b"SL-R004", self.call("--steps", "0", *run, exe=CLI, status=4).stderr)
        self.call(FLAG, *run, exe=CLI)

    def test_stack(self):
        cmd = ["exec", "Expand.slb", "Deep", "550"]
        self.assertIn(b"SL-R004", self.call(*cmd, "1", status=4).stderr)
        self.assertEqual(self.call(FLAG, *cmd, "1").stdout.strip(), b"551")
        result = self.call(FLAG, *cmd, "0", status=4)
        profile = json.loads(result.stderr.splitlines()[-1])
        self.assertEqual(profile["max_depth"], 551)
        self.assertEqual(len(profile["failure"]["frames"]), 128)

    def test_heap(self):
        cmd = ["exec", "Expand.slb", "Grow"]
        self.assertIn(b"SL-R005", self.call("--steps", "0", *cmd, status=4).stderr)
        result = self.call(FLAG, *cmd)
        self.assertEqual(result.stdout.strip(), b"2100000")
        memory = json.loads(result.stderr.splitlines()[-1])["memory"]
        self.assertGreater(memory["peak_bytes"], 32 * 2**20)
        self.assertEqual(memory["live_bytes"], 0)
        self.call(FLAG, "--timeout-ms", "1", *cmd, status=4)

    @unittest.skipUnless(WIN, "Windows diagnostic log")
    def test_log(self):
        self.call(FLAG, "exec", "Expand.slb", "Deep", "140", "0", status=4)
        path = sorted((self.cwd / "error").glob("log_*.log"))[-1]
        entry = json.loads(path.read_text(encoding="utf8").splitlines()[-1])
        self.assertEqual((entry["command"], entry["input"]), ("exec", "Expand.slb"))

    def test_conflicts(self):
        for opts in ([FLAG], ["--compiler-budget"], ["--steps", "0"], ["--max-frames", "2"],
                     ["--heap-mib", "1"], ["--control", "pipe"]):
            for args in ([FLAG, *opts], [*opts, FLAG]):
                self.call(*args, "exec", "Expand.slb", "Main", status=2)
        self.call(FLAG, "verify", "Expand.slb", status=2)


if __name__ == "__main__":
    unittest.main()
