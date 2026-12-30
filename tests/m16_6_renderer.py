"""Windows renderer selection and deterministic context rejection."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / "sunless.exe"
HOST = ROOT / "win-engine.exe"
VM = ROOT / "sunless-vm.exe"


@unittest.skipUnless(os.name == "nt", "Windows graphics host")
class Renderer(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.cwd = Path(tmp.name)
        (self.cwd / "Frame.sun").write_bytes((ROOT / "demos/gdi/Frame.sun").read_bytes())

    def call(self, *args, **settings):
        env = {k: v for k, v in os.environ.items() if not k.startswith("SUNLESS_")}
        env.update(settings)
        return subprocess.run(args, cwd=self.cwd, env=env, capture_output=True, timeout=60)

    def test_options(self):
        for opts in ([], ["unknown"], ["auto", "--renderer", "software"]):
            self.assertEqual(self.call(CLI, "--renderer", *opts, "run", "Frame.sun").returncode, 2)
        for cmd in ("check", "build", "verify"):
            self.assertEqual(self.call(CLI, "--renderer", "auto", cmd, "Frame.sun").returncode, 2)
        self.assertNotEqual(self.call(CLI, "--renderer", "auto", "run", "Frame.sun").returncode, 0)
        self.assertEqual(self.call(VM, "--renderer", "opengl", "exec", "missing.slb", "Main").returncode, 2)

    def test_selection(self):
        def draw(*args):
            return self.call(CLI, *args, "--allow", "console.write", "run", "Frame.sun")
        default = draw()
        self.assertEqual(default.returncode, 0, default.stderr)
        self.assertEqual(default.stderr, b"")
        software = draw("--renderer", "software")
        self.assertEqual((software.returncode, software.stdout, software.stderr), (0, default.stdout, b""))
        auto = draw("--renderer", "auto", "--vm-unlimited")
        self.assertEqual(auto.returncode, 0, auto.stderr)
        strict = draw("--renderer", "opengl")
        if b"renderer: opengl" in auto.stderr:
            self.assertEqual(strict.returncode, 0, strict.stderr)
            self.assertIn(b" core (", strict.stderr)
            terrain = self.call(HOST, "--opengl", "--terrain")
            self.assertEqual(terrain.returncode, 0, terrain.stderr)
            scaled = self.call(HOST, "--opengl", "--scaled", SUNLESS_UI_SCALE="150", SUNLESS_RENDER_SCALE="50")
            self.assertEqual(scaled.returncode, 0, scaled.stderr)
        else:
            self.assertIn(b"renderer: software", auto.stderr)
            self.assertNotEqual(strict.returncode, 0)
            self.assertIn(b"Core Profile initialization failed", strict.stderr)

    def test_fallback(self):
        failed = self.call(HOST, "--opengl", "--terrain", SUNLESS_TEST_GL_REJECT="1")
        self.assertNotEqual(failed.returncode, 0)
        self.assertIn(b"Core Profile initialization failed", failed.stderr)
        auto = self.call(HOST, "--auto", "--terrain", SUNLESS_TEST_GL_REJECT="1")
        self.assertEqual(auto.returncode, 0, auto.stderr)
        self.assertIn(b"renderer: software", auto.stderr)


if __name__ == "__main__":
    unittest.main()
