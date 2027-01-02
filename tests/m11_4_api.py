"""Host API agreement across the CLI, both compilers, packers and SLB verifier."""
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import subprocess as sp
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
WIN = os.name == 'nt'
CLI = Path(os.environ.get('SUNLESS', ROOT / ('sunless.exe' if WIN else 'sunless'))).resolve()
VM = Path(os.environ.get('SUNLESS_VM', ROOT / ('sunless-vm.exe' if WIN else 'sunless-vm'))).resolve()
API = json.loads((ROOT / 'spec/api/v1.json').read_text(encoding='utf-8'))
VERSION = API['version']
MODULES = json.loads((ROOT / 'tools/stdlib.json').read_text(encoding='utf-8'))
DRIVER = ROOT / 'compiler_sun/driver.slb'


def run(*args, expected=0, cwd=ROOT):
    p = sp.run(args, cwd=cwd, capture_output=True, timeout=185)
    if p.returncode != expected:
        raise AssertionError((expected, p.returncode, p.stdout[:120], p.stderr[:300]))
    return p.stdout.strip()


def source():
    imports = ''.join('use ' + name + ' as ' + ('Lib' + name.split('.')[-1].capitalize()) + '\n'
                      for name in MODULES)
    return 'module Contract\n' + imports + """pub proc Names in [] read [] edit [] fx [fs.read] out Result<List<Text>,IoError>
  do
    run names:Result<List<Text>,IoError> := (LibFs.ListDir ["."] [] [])
  give (take names)
end
pub op Size in [v:Text] read [] edit [] fx [] out U64 give (LibText.ByteLength v) end
pub proc InputProbe in [] read [] edit [] fx [console.write] out I32
  do
    run ok:Bool := (LibInput.Bind [63 3 335] [] [])
    run invalid:Bool := (LibInput.Bind [64 3 335] [] [])
    run held:Bool := (LibInput.Action [63] [] [])
    run cp:I32 := (LibInput.TextAt [-1] [] [])
    run axis:I32 := (LibInput.Axis [4 6] [] [])
    run count:I32 := (LibInput.TextCount [] [] [])
    run bad:Bool := (LibInput.Down [-1] [] [])
    when (or (not ok) (or invalid (or held bad))) do return 1 end
  give (if (and (eq cp -1) (and (eq count 0) (eq axis 0))) 0 2)
end
pub op Main in [] read [] edit [] fx [] out I32 give 7 end
"""


class Contract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        (ROOT / '.tmp').mkdir(exist_ok=True)
        tmp = tempfile.TemporaryDirectory(dir=ROOT / '.tmp')
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        cls.src, cls.module = cls.folder / 'Contract.sun', cls.folder / 'api.slb'
        cls.src.write_bytes(source().encode())
        run(CLI, '--require-api', VERSION, 'build', cls.src.name,
            *(['-o'] if WIN else []), cls.module.name, cwd=cls.folder)
        cls.raw = cls.module.read_bytes()

    def test_version(self):
        for exe in CLI, VM:
            self.assertEqual(run(exe, '--api-version'), VERSION.encode())
            self.assertEqual(run(exe, '--require-api', VERSION, 'verify', DRIVER), b'OK SLB4')
            self.assertEqual(run(exe, '--require-api', '1.0.0', 'verify', DRIVER), b'OK SLB4')
            self.assertEqual(run(exe, '--require-api', '1.1.0', 'verify', DRIVER), b'OK SLB4')
            self.assertEqual(run(exe, '--require-api', '1.5.0', 'verify', DRIVER), b'OK SLB4')
            major, minor, patch = map(int, VERSION.split('.'))
            future_minor = f'{major}.{minor+1}.0'
            future_patch = f'{major}.{minor}.{patch+1}'
            for invalid in ('0.9.9', '2.0.0', future_minor, future_patch, '1.0', '1.0.0.',
                            '+1.0.0', '01.0.0', '1..0', '1.0.65536', '', '1.0.0x'):
                run(exe, '--require-api', invalid, 'verify', DRIVER, expected=2, cwd=self.folder)
            run(exe, '--require-api', VERSION, '--require-api', VERSION,
                'verify', DRIVER, expected=2, cwd=self.folder)
            run(exe, '--save-root', self.folder, '--save-app', 'denied', '--require-api', '2.0.0',
                'exec', self.module, 'Main', expected=2, cwd=self.folder)
            self.assertFalse((self.folder / 'app-denied').exists())

    def test_interfaces(self):
        run(sys.executable, ROOT / 'tools/api_contract.py')
        self.assertEqual(len(API['operations']), 185)
        for op, count, result in [('DefineSprite', 2, 'Bool'), ('OpenSprite', 1, 'I32'),
                                  ('DefineSpriteAsync', 2, 'I32'), ('OpenSpriteAsync', 1, 'I32')]:
            row = API['operations']['std.console.resources.' + op]
            self.assertEqual((row['params'], row['result'], row['effect'], row['inputs']),
                             (['Text'] * count, result, 'console.write', 0))
        for name in API['operations']:
            self.assertIn(name.encode(), self.raw, name)
        other = self.folder / 'guest.slb'
        run(sys.executable, ROOT / 'tools/sunlessc.py', '--vm', VM, self.src, other)
        self.assertEqual(self.raw, other.read_bytes())
        self.assertEqual(run(VM, 'verify', other), b'OK SLB4')
        self.assertEqual(run(VM, 'exec', other, 'Size', 'abc'), b'3')
        self.assertEqual(run(VM, '--require-api', VERSION, 'exec', other, 'Main'), b'7')
        self.assertEqual(run(VM, '--allow', 'console.write', 'exec', other, 'InputProbe'), b'0')
        run(VM, 'exec', other, 'InputProbe', expected=5, cwd=self.folder)
        run(VM, 'exec', other, 'Names', expected=5, cwd=self.folder)

    def rejected(self, body):
        path = self.folder / 'bad.slb'
        path.write_bytes(body + sha256(body).digest())
        self.assertIn(b'SL-B001', sp.run([VM, 'verify', path], cwd=self.folder,
                      capture_output=True, timeout=20).stderr)
        run(VM, 'verify', path, expected=3, cwd=self.folder)
        run(VM, 'exec', path, 'Main', expected=3, cwd=self.folder)

    def test_unknown_graphics_operation(self):
        body = self.raw[:-32]
        self.assertEqual(body.count(b'std.console.gfx.Down'), 1)
        self.rejected(body.replace(b'std.console.gfx.Down', b'std.console.gfx.Dawn'))

    def test_incorrect_effect(self):
        # A superset still contains fs.read but is not the declared API.
        body = bytearray(self.raw[:-32])
        pos = body.index(b'std.fs.ReadAll') + len(b'std.fs.ReadAll') + 5*4
        self.assertEqual(struct.unpack_from('<I', body, pos)[0], 2)
        struct.pack_into('<I', body, pos, 6)
        self.rejected(body)

    def test_incorrect_type(self):
        body = bytearray(self.raw[:-32])
        pos = body.index(b'std.console.gfx.Down') + len(b'std.console.gfx.Down') + 6*4
        self.assertEqual(struct.unpack_from('<I', body, pos)[0], 1)
        struct.pack_into('<I', body, pos, 2)
        self.rejected(body)


if __name__ == '__main__':
    unittest.main(verbosity=2)
