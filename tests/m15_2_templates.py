"""Compile isolated copies, compare both compiler paths and probe the pure logic."""
from pathlib import Path
import shutil
import sys
import tempfile
import unittest

from m11_4_api import ROOT, CLI, VM, WIN, run

sys.path.insert(0, str(ROOT / 'tools'))
import sunapp

TEMPLATES = ROOT / 'examples/templates'


class Templates(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.apps = {}
        for kind, name in [('game', 'Lamps.sun'), ('desktop', 'Tasks.sun')]:
            folder = Path(tmp.name) / kind
            folder.mkdir()
            for item in (name, 'app.json'):
                shutil.copyfile(TEMPLATES / kind / item, folder / item)
            run(CLI, 'build', name, *(['-o'] if WIN else []), 'main.slb', cwd=folder)
            cls.apps[kind] = folder

    def test_packages(self):
        for kind, folder in self.apps.items():
            source, = folder.glob('*.sun')
            self.assertLess(source.stat().st_size, 8192)
            self.assertEqual(run(VM, 'verify', 'main.slb', cwd=folder), b'OK SLB4')
            config = folder / 'app.json'
            package = sunapp.build(config, source)
            self.assertEqual(package, sunapp.build(config))
            manifest, _, _, _ = sunapp.snapshot(package)
            self.assertEqual(manifest['id'], 'starter-' + kind)
            self.assertEqual(manifest['permissions'], ['console.write'])
            self.assertFalse(manifest['assets'])
            run(VM, 'exec', 'main.slb', 'Main', cwd=folder, expected=5)

    def value(self, kind, entry, *args):
        return int(run(VM, 'exec', 'main.slb', entry, *map(str, args), cwd=self.apps[kind]))

    @unittest.skipUnless(WIN, "Windows graphical host")
    def test_windows_preview(self):
        for kind, entry in [('game', 'Play'), ('desktop', 'Show')]:
            self.assertEqual(run(CLI, '--allow', 'console.write', '--timeout-ms', '6000',
                                 'exec', 'main.slb', entry, '4', cwd=self.apps[kind]), b'0')

    def test_lamps(self):
        for board in range(32):
            for slot, mask in enumerate([3, 7, 14, 28, 24]):
                self.assertEqual(self.value('game', 'Move', board, slot), board ^ mask)
        for slot in (-1, 5):
            self.assertEqual(self.value('game', 'Move', 11, slot), 11)
        first = self.value('game', 'Move', 0, 0)
        self.assertEqual(self.value('game', 'Move', first, 3), 31)

    def test_toggle(self):
        for state in range(8):
            for row in range(3):
                self.assertEqual(self.value('desktop', 'Toggle', state, row), state ^ (1 << row))
        for row in (-1, 3):
            self.assertEqual(self.value('desktop', 'Toggle', 5, row), 5)

    def test_hit(self):
        for row in range(3):
            top = 94 + row * 70
            for x, y, expected in [(48, top, row), (551, top+55, row),
                                   (47, top, -1), (552, top, -1),
                                   (48, top-1, -1), (48, top+56, -1)]:
                self.assertEqual(self.value('desktop', 'Hit', x, y), expected)


if __name__ == '__main__':
    unittest.main(verbosity=2)
