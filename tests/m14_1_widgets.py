"""Compile the UI and exercise its controls without a window."""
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


class Widget(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = tmp.name
        for source in SRC.glob("*.sun"):
            shutil.copyfile(source, Path(tmp.name) / source.name)
        subprocess.run([CLI, "build", "WidgetDemo.sun", *(["-o"] if WIN else []),
                        "widget.slb"], cwd=cls.folder, check=True, timeout=240)
        subprocess.run([VM, "verify", "widget.slb"], cwd=cls.folder, check=True)


        subprocess.run([CLI, "build", "WidgetChecks.sun", *(["-o"] if WIN else []),
                        "checks.slb"], cwd=cls.folder, check=True, timeout=240)

    def check_widget(self, name):
        out = subprocess.check_output([VM, "exec", "checks.slb", name],
                                      cwd=self.folder, timeout=60)
        self.assertEqual(out.strip(), b"0", name)

    def test_layout(self):
        self.check_widget("Layout")

    def test_focus(self):
        self.check_widget("Focus")

    def test_pad(self):
        self.check_widget("Pad")

    def test_themes(self):
        self.check_widget("Themes")

    def test_hungarian(self):
        self.check_widget("Hungarian")

    def test_field(self):
        self.check_widget("Field")

    def test_button(self):
        self.check_widget("Button")

    def test_rows(self):
        self.check_widget("Rows")

    def test_dialog(self):
        self.check_widget("Dialog")


if __name__ == "__main__":
    unittest.main()
