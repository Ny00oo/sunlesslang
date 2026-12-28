"""Exercise the actual SLB4 scene framework without opening a window."""
import json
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


class Scenes(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = tmp.name
        for source in SRC.glob("*.sun"):
            shutil.copyfile(source, Path(tmp.name) / source.name)
        subprocess.run([CLI, "build", "SceneDemo.sun", *(["-o"] if WIN else []),
                            "SceneDemo.slb"], cwd=cls.folder, check=True, timeout=240)
        subprocess.run([VM, "verify", "SceneDemo.slb"], cwd=cls.folder, check=True)

    def call(self, entry, *args):
        return json.loads(subprocess.check_output(
            [VM, "exec", "SceneDemo.slb", entry, *map(str, args)], cwd=self.folder, timeout=30))

    def test_scene_transition_and_scheduler(self):
        self.assertEqual(self.call("Main"), 0)

    def test_parent_transform_and_cycle(self):
        self.assertEqual(self.call("Hierarchy"), 0)

    def test_full_chain_and_stale_id(self):
        self.assertEqual(self.call("Capacity"), 0)

    def test_pause_stop_epoch_and_transform_overflow(self):
        self.assertEqual(self.call("Boundaries"), 0)


if __name__ == "__main__":
    unittest.main()
