"""Exercise actual SLB4 file calls and terminate only our own instrumented VM."""
import json
import os
from pathlib import Path
import subprocess as sp
import tempfile
import threading
import unittest

ROOT = Path(__file__).resolve().parents[1]
WIN = os.name == 'nt'
VM = ROOT / ('sunless-vm.exe' if WIN else 'sunless-vm')
STAGE = ROOT / ('vm-stage.exe' if WIN else 'vm-storage')
CLI = ROOT / ('sunless.exe' if WIN else 'sunless')


class Storage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        (ROOT / '.tmp').mkdir(exist_ok=True)
        cls.temp = tempfile.TemporaryDirectory(dir=ROOT / '.tmp')
        cls.base = Path(cls.temp.name)
        cls.module = cls.base / 'output.slb'
        sp.run([CLI, 'build', 'examples/bootstrap/Output.sun', *(['-o'] if WIN else []),
                cls.module.relative_to(ROOT) if WIN else cls.module], cwd=ROOT, check=True, timeout=120)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def setUp(self):
        self.root = self.base / self._testMethodName
        self.root.mkdir()
        self.app = self.root / 'app-demo'
        self.assets = self.base / (self._testMethodName + '-assets')
        self.assets.mkdir()
        (self.assets / 'large').write_bytes(b'x' * 70000)

    def args(self, *args, app='demo', vm=VM, flags=()):
        return [vm, '--save-root', self.root, '--save-app', app, *flags,
                'exec', self.module, *map(str, args)]

    def call_vm(self, *args, ok=True, **kwargs):
        p = sp.run(self.args(*args, **kwargs), capture_output=True, timeout=60, cwd=self.base)
        self.assertEqual(p.returncode, 0, p.stderr)
        self.assertEqual(json.loads(p.stdout)['tag'], 'Ok' if ok else 'Err', p.stdout)

    def pair(self, x, **kwargs):
        self.call_vm('SavePair', 'save:0', x, 2, **kwargs)

    def test_isolation(self):
        self.pair(1)
        self.pair(3, app='other')
        self.assertEqual((self.app / '0a').read_bytes()[60:], b'\x01\x02')
        self.assertEqual((self.root / 'app-other/0a').read_bytes()[60:], b'\x03\x02')
        for path in ('../escape', 'save:4', 'save:0/../1', 'save:00', 'file', 'C:\\file'):
            self.call_vm('SavePair', path, 1, 2, ok=False)
        self.call_vm('CopyFile', 'large', 'save:1', ok=False)
        self.call_vm('CopyFile', 'save:0', 'save:1')
        self.assertEqual((self.app / '1a').read_bytes()[60:], b'\x01\x02')
        for app in ('..', '../bad', 'UPPER', 'a:b', 'a/b', 'x'*31):
            self.assertEqual(sp.run(self.args('SavePair', 'save:0', 0, 0, app=app),
                                    cwd=self.base, capture_output=True).returncode, 2)
        self.assertFalse((self.root / 'escape').exists())

    def test_run_source(self):
        src = self.base / 'Output.sun'
        src.write_text((ROOT / 'examples/bootstrap/Output.sun').read_text() + """
pub proc Main in [] read [] edit [] fx [fs.write] out Result<Unit,IoError>
  do
    run saved:Result<Unit,IoError> := (SavePair ["save:2" 10 11] [] [])
  give (take saved)
end
""", encoding='utf-8')
        p = sp.run([CLI, '--save-root', self.root, '--save-app', 'demo', 'run', src.name,
                    *([] if WIN else ['Main'])], cwd=self.base, capture_output=True, timeout=90)
        self.assertEqual(p.returncode, 0, p.stderr)
        self.assertEqual((self.app / '2a').read_bytes()[60:], bytes([10, 11]))

    def test_denials(self):
        for flags in ([], ['--save-root', self.root], ['--save-app', 'demo'],
                      ['--save-root', self.root, '--save-app', 'demo', '--allow-write', self.root]):
            p = sp.run([VM, *flags, 'exec', self.module, 'SavePair', 'save:0', '1', '2'],
                       capture_output=True, cwd=self.base)
            self.assertNotEqual(p.returncode, 0)
        self.assertFalse(self.app.exists())
        p = sp.run(self.args('SavePair', 'save:0', 1, 2, flags=['--io-bytes', '1']),
                   capture_output=True, cwd=self.base)
        self.assertIn(b'SL-R010', p.stderr)
        self.assertFalse((self.app / '0a').exists())

    def test_repair(self):
        self.pair(1)
        self.pair(2)
        (self.app / '0b').write_bytes(b'SLSV')
        self.call_vm('CopyFile', 'save:0', 'save:1')
        self.assertEqual((self.app / '1a').read_bytes()[60:], b'\x01\x02')
        self.pair(9)
        self.assertEqual((self.app / '0b').read_bytes()[60:], b'\x09\x02')
        (self.app / '0b').write_bytes((self.app / '1a').read_bytes())
        self.pair(8, ok=False)

    def test_quota(self):
        # Fill the entire logical allowance with a valid record, including its header.
        with (self.assets / 'full').open('wb') as f:
            f.truncate(8*1024*1024-60)
        self.call_vm('CopyFile', 'full', 'save:1', flags=['--allow-read', self.assets])
        self.assertEqual((self.app / '1a').stat().st_size, 8*1024*1024)
        self.pair(6, ok=False)
        self.assertFalse((self.app / '0a').exists())
        self.pair(7, app='other')
        # A smaller write fits even when full. Keep charging its larger backup
        # until that generation has also rotated out.
        self.call_vm('SavePair', 'save:1', 1, 2)
        self.pair(6, ok=False)
        self.call_vm('SavePair', 'save:1', 3, 4)
        self.pair(6)
        self.assertEqual((self.app / '0a').read_bytes()[60:], bytes([6, 2]))

    def test_links(self):
        self.pair(1)
        target = self.assets / 'large'
        os.link(target, self.app / '0b')
        self.pair(2, ok=False)
        self.assertEqual(target.stat().st_size, 70000)
        if not WIN:
            (self.root / 'app-alias').symlink_to(self.app)
            p = sp.run(self.args('SavePair', 'save:0', 2, 2, app='alias'),
                       capture_output=True, cwd=self.base)
            self.assertEqual(p.returncode, 2)

    def test_forced_exit(self):
        self.pair(1)
        self.pair(3)
        for phase in ('created', 'partial', 'flushed', 'published'):
            cmd = self.args('CopyFile', 'large', 'save:0', vm=STAGE,
                            flags=['--allow-read', self.assets])
            with sp.Popen(cmd, stdin=sp.PIPE, stderr=sp.PIPE, stdout=sp.PIPE, cwd=self.base,
                          env=dict(os.environ, SUNLESS_SAVE_STOP=phase)) as p:
                timer = threading.Timer(60, p.kill)
                timer.start()
                try:
                    self.assertEqual(p.stderr.readline().strip(), ('save '+phase).encode())
                    other = sp.run(self.args('SavePair', 'save:0', 4, 5),
                                   capture_output=True, cwd=self.base, timeout=15)
                    self.assertEqual(other.returncode, 2)
                finally:
                    timer.cancel()
                    p.kill()
                    p.wait(timeout=10)
            self.call_vm('CopyFile', 'save:0', 'save:1')
            self.assertFalse((self.app / 'pending').exists())
            latest = max((self.app / '1a', self.app / '1b'),
                         key=lambda f: int.from_bytes(f.read_bytes()[40:48], 'little') if f.exists() else 0)
            expected = b'x'*70000 if phase == 'published' else b'\x03\x02'
            self.assertEqual(latest.read_bytes()[60:], expected)


if __name__ == '__main__':
    unittest.main(verbosity=2)
