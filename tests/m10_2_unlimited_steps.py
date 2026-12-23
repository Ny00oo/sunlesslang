"""Windows CLI and VM regression tests for M10.2. Run with py -3."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / "sunless.exe"
VM = ROOT / "sunless-vm.exe"
SOURCE = """module Loop
pub proc Main in [] read [] edit [] fx [] out I32
  do
    var i:I32 := 0
    while (lt i 250000) do
      set i := (add i 1)
    end
  give (sub i 250000)
end
"""


class Steps(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.cwd = Path(temp.name)
        (self.cwd / "Loop.sun").write_text(SOURCE, encoding="ascii")
        self.call(CLI, "build", "Loop.sun", "-o", "Loop.slb")

    def call(self, exe, *args, status=0):
        result = subprocess.run([exe, *args], cwd=self.cwd, capture_output=True,
                                timeout=60, env=dict(os.environ, SUNLESS_PROFILE="json-v2"))
        self.assertEqual(result.returncode, status, (exe, args, result.stderr[:1000]))
        return result

    def test_execution(self):
        for exe, cmd in ((CLI, ("run", "Loop.sun")), (CLI, ("exec", "Loop.slb", "Main")),
                         (VM, ("exec", "Loop.slb", "Main"))):
            with self.subTest(binary=exe.name, command=cmd[0]):
                result = self.call(exe, "--steps", "0", *cmd)
                total = json.loads(result.stderr.splitlines()[-1])["instructions"]
                self.assertGreater(total, 1_000_000)
                for limit in (None, 100, total - 1):
                    flags = () if limit is None else ("--steps", str(limit))
                    failed = self.call(exe, *flags, *cmd, status=4)
                    self.assertIn(b"SL-R003 instruction budget exceeded", failed.stderr)
                    report = json.loads(failed.stderr.splitlines()[-1])
                    self.assertEqual(report["failure"]["code"], "SL-R003")
                    self.assertEqual(report["instructions"], limit or 1_000_000)
                # The low 32 bits of 2**32 + 100 would prematurely stop this loop.
                for limit in (total, 2**32 + 100, 50_000_000_000, 2**64 - 1):
                    ok = self.call(exe, "--steps", str(limit), *cmd)
                    self.assertEqual(ok.stdout, result.stdout)
                    self.assertEqual(json.loads(ok.stderr.splitlines()[-1])["instructions"], total)

    def test_arguments(self):
        for exe in (CLI, VM):
            self.assertIn(b"--steps N (0 = unlimited)", self.call(exe, "--help").stdout)
            for value in ("0", "500000001", "999999999999", str(2**64 - 1)):
                self.call(exe, "--steps", value, "verify", "Loop.slb")
            for value in ("", " 1", "1 ", "+1", "-1", "12x", "0x0", str(2**64)):
                self.call(exe, "--steps", value, "verify", "Loop.slb", status=2)
            for extra in (("--steps", "1"), ("--compiler-budget",)):
                self.call(exe, "--steps", "0", *extra, "exec", "Loop.slb", "Main", status=2)


if __name__ == "__main__":
    unittest.main()
