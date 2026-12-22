"""Run with py -3 tests/m9_3_error_log.py after mingw32-make windows."""
from datetime import datetime
import json
import os
import re
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / 'sunless.exe'
VM = ROOT / 'sunless-vm.exe'


class DailyLog(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.cwd = Path(tmp.name)
        self.logs = self.cwd / 'error'
        (self.cwd / 'Hello.sun').write_bytes((ROOT / 'examples/hello/src/App.sun').read_bytes())

    def call(self, status, *args, exe=CLI):
        p = subprocess.run([exe, *args], cwd=self.cwd, capture_output=True, timeout=60)
        self.assertEqual(p.returncode, status, (args, p.stdout, p.stderr))
        return p

    def rows(self):
        rows = []
        for f in sorted(self.logs.glob('log_*.log')):
            for line in f.read_text(encoding='utf-8').splitlines():
                row = json.loads(line)
                stamp = datetime.strptime(row['timestamp'], '%Y-%m-%d %H:%M:%S')
                self.assertEqual(f.name, stamp.strftime('log_%Y-%m-%d.log'))
                self.assertTrue(row['message'] and row['hint'] and row['exit'])
                rows.append(row)
        return rows

    def test_ai_guide(self):
        guide = (ROOT / 'SUNLESS_AI_PROMPT.md').read_bytes()
        for exe in CLI, VM:
            with self.subTest(exe=exe.name):
                result = self.call(0, '--ai-guide', exe=exe)
                self.assertEqual(result.stderr, b'')
                self.assertEqual(result.stdout, guide)
        self.assertFalse(self.logs.exists())

    def test_guide_signatures(self):
        std = json.loads((ROOT / 'tools/stdlib.json').read_text(encoding='utf-8'))
        text = (ROOT / 'SUNLESS_AI_PROMPT.md').read_text(encoding='utf-8')
        for module in ('std.console.gfx', 'std.console.draw', 'std.console.media', 'std.console.audio'):
            self.assertIn('use ' + module + ' as ', text)
            declarations = re.findall(r'pub proc .*?(?= do )', std[module])
            self.assertTrue(declarations, module)
            for decl in declarations:
                self.assertIn(decl + '\n', text)

    def test_guide_template(self):
        guide = (ROOT / 'SUNLESS_AI_PROMPT.md').read_text(encoding='utf-8')
        source, = re.findall(r'^```sun\n(.*?)^```
        self.call(0, 'check', 'Hello.sun')
        self.assertFalse((self.cwd / 'Hello.slb').exists())
        self.call(0, '--allow', 'console.write', 'run', 'Hello.sun')
        self.assertFalse(self.logs.exists())
        before = datetime.now().date()
        p = self.call(5, 'run', 'Hello.sun')
        self.assertIn(b'SL-F002', p.stderr)
        first, = self.rows()
        self.assertEqual(first['category'], 'PERMISSION_ERROR')
        self.assertEqual(first['code'], 'SL-F002')
        self.assertIn('--allow console.write', first['hint'])
        self.assertEqual(first['argv'][1:], ['run', 'Hello.sun'])
        arg = 'árvíz "x"\nnext.slb'
        self.call(3, 'verify', arg, exe=VM)
        a, b = self.rows()
        self.assertEqual(a, first)
        self.assertEqual(b['argv'][-1], arg)
        self.assertEqual(b['category'], 'IO_ERROR')
        if before == datetime.now().date():
            self.assertEqual(len(list(self.logs.iterdir())), 1)
        self.call(0, 'build', 'Hello.sun')
        self.call(0, 'verify', 'Hello.slb')
        self.assertEqual(self.rows(), [a, b])

    def test_traps(self):
        (self.cwd / 'Crash.sun').write_text(
            'module Crash\nop Ratio in [x:I32] read [] edit [] fx [] out I32\n'
            '  give (div 7 x)\nend\npub op Main in [] read [] edit [] fx [] out I32\n'
            '  give (Ratio 0)\nend\n', encoding='utf-8')
        self.call(4, 'run', 'Crash.sun')
        row, = self.rows()
        self.assertEqual(row['code'], 'SL-R002')
        self.assertEqual(row['source'], 'Crash.sun')
        self.assertEqual(row['line'], 3)
        self.assertGreater(row['column'], 0)
        self.assertEqual([s['function'] for s in row['trace']], ['Ratio', 'Main'])
        self.call(0, 'build', 'Crash.sun')
        self.call(4, '--steps', '1', 'exec', 'Crash.slb', 'Main')
        self.assertEqual(self.rows()[-1]['code'], 'SL-R003')
        self.assertIn('--steps', self.rows()[-1]['hint'])

    def test_compiler(self):
        bad = self.cwd / 'Bad.sun'
        bad.write_text('module Bad\npub op Main in [] read [] edit [] fx [] out I32\n  give true\nend\n')
        self.call(1, 'check', bad.name)
        row, = self.rows()
        self.assertEqual((row['category'], row['code'], row['line']), ('CHECK_ERROR', 'SL-T001', 3), row)
        bad.write_text('module Bad\nop Bad')
        self.call(1, 'build', bad.name)
        row = self.rows()[-1]
        self.assertEqual((row['category'], row['code'], row['line']), ('COMPILE_ERROR', 'SL-P001', 2), row)
        self.call(1, 'run', 'missing.sun')
        self.assertEqual(self.rows()[-1]['category'], 'IO_ERROR')

    def test_propagated_io(self):
        (self.cwd / 'App.sun').write_text(
            'module App\nuse std.fs as Fs\n'
            'pub proc Main in [] read [] edit [] fx [fs.read] out Result<Unit,IoError>\n'
            '  do\n    try contents:Bytes := (Fs.ReadAll ["absent.bin" 32] [] [])\n'
            '  give (tag Result<Unit,IoError> Ok unit)\nend\n')
        self.call(1, '--allow-read', '.', 'run', 'App.sun')
        row, = self.rows()
        self.assertEqual(row['category'], 'IO_ERROR', row)
        self.assertIn('absent.bin', row['message'])
        self.assertEqual((row['source'], row['line']), ('App.sun', 5), row)
        self.assertEqual(row['trace'][-1]['function'], 'Main')
        (self.cwd / 'absent.bin').write_bytes(b'data')
        self.call(0, '--allow-read', '.', 'run', 'App.sun')
        self.assertEqual(self.rows(), [row])

    def test_import(self):
        (self.cwd / 'App.sun').write_text(
            'module App\nuse Calc as C\npub op Main in [] read [] edit [] fx [] out I32\n'
            '  give (C.Ratio 0)\nend\n')
        lib = self.cwd / 'Calc.sun'
        lib.write_text('module Calc\npub op Ratio in [x:I32] read [] edit [] fx [] out I32\n'
                       '  give (div 7 x)\nend\n')
        self.call(4, 'run', 'App.sun')
        row, = self.rows()
        self.assertEqual((row['source'], row['line']), ('Calc.sun', 3), row)
        lib.write_text(lib.read_text().replace('(div 7 x)', 'false'))
        self.call(1, 'build', 'App.sun')
        row = self.rows()[-1]
        self.assertEqual((row['source'], row['line'], row['code']), ('Calc.sun', 3, 'SL-T001'), row)

    def test_exit_and_verify(self):
        (self.cwd / 'Exit.sun').write_text(
            'module Exit\npub op Main in [] read [] edit [] fx [] out I32 give 23 end\n')
        self.call(23, 'run', 'Exit.sun')
        row, = self.rows()
        self.assertEqual(row['code'], 'EXIT_STATUS')
        self.call(0, 'build', 'Exit.sun')
        self.call(0, 'exec', 'Exit.slb', 'Main')
        self.assertEqual(self.rows(), [row])
        (self.cwd / 'bad.slb').write_bytes(b'broken')
        self.call(3, 'verify', 'bad.slb')
        self.assertEqual(self.rows()[-1]['category'], 'VERIFY_ERROR')

    def test_grants(self):
        self.call(5, 'exec', ROOT / 'compiler_sun/driver.slb', 'Compile', 'a', 'b')
        self.assertIn('--allow-write', self.rows()[-1]['hint'])
        self.call(5, '--allow-write', '.', 'exec', ROOT / 'compiler_sun/driver.slb', 'Compile', 'a', 'b')
        self.assertIn('--allow-read', self.rows()[-1]['hint'])

    def test_no_overwrite(self):
        target = self.cwd / 'taken.slb'
        target.write_bytes(b'keep')
        self.call(1, 'build', 'Hello.sun', '-o', target.name)
        row, = self.rows()
        self.assertEqual((row['category'], row['code']), ('IO_ERROR', 'SL-C003'))
        self.assertEqual(target.read_bytes(), b'keep')

    def test_concurrent_append(self):
        names = [f'missing-{i}.slb' for i in range(8)]
        jobs = [subprocess.Popen([VM, 'verify', name], cwd=self.cwd,
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                for name in names]
        self.assertEqual([p.wait(timeout=30) for p in jobs], [3] * len(names))
        self.assertCountEqual([row['input'] for row in self.rows()], names)

    def test_no_redirect(self):
        self.logs.mkdir()
        target = self.cwd / 'protected'
        target.write_bytes(b'unchanged')
        os.link(target, self.logs / datetime.now().strftime('log_%Y-%m-%d.log'))
        self.call(5, 'run', 'Hello.sun')
        self.assertEqual(target.read_bytes(), b'unchanged')

    def test_unavailable_directory(self):
        self.logs.write_bytes(b'keep')
        self.assertIn(b'SL-F002', self.call(5, 'run', 'Hello.sun').stderr)
        self.assertEqual(self.logs.read_bytes(), b'keep')


if __name__ == '__main__':
    unittest.main(verbosity=2)
, guide, re.M | re.S)
        self.assertIn(len(source.splitlines()), range(60, 91))
        game = self.cwd / 'Game.sun'
        try:
            game.write_text(source, encoding='utf-8', newline='\n')
            self.call(0, 'check', game.name)
            self.assertFalse((self.cwd / 'Game.slb').exists())
            self.assertFalse(self.logs.exists())
        finally:
            game.unlink(missing_ok=True)

    def test_append_and_success(self):
        self.call(0, 'check', 'Hello.sun')
        self.assertFalse((self.cwd / 'Hello.slb').exists())
        self.call(0, '--allow', 'console.write', 'run', 'Hello.sun')
        self.assertFalse(self.logs.exists())
        before = datetime.now().date()
        p = self.call(5, 'run', 'Hello.sun')
        self.assertIn(b'SL-F002', p.stderr)
        first, = self.rows()
        self.assertEqual(first['category'], 'PERMISSION_ERROR')
        self.assertEqual(first['code'], 'SL-F002')
        self.assertIn('--allow console.write', first['hint'])
        self.assertEqual(first['argv'][1:], ['run', 'Hello.sun'])
        arg = 'árvíz "x"\nnext.slb'
        self.call(3, 'verify', arg, exe=VM)
        a, b = self.rows()
        self.assertEqual(a, first)
        self.assertEqual(b['argv'][-1], arg)
        self.assertEqual(b['category'], 'IO_ERROR')
        if before == datetime.now().date():
            self.assertEqual(len(list(self.logs.iterdir())), 1)
        self.call(0, 'build', 'Hello.sun')
        self.call(0, 'verify', 'Hello.slb')
        self.assertEqual(self.rows(), [a, b])

    def test_traps(self):
        (self.cwd / 'Crash.sun').write_text(
            'module Crash\nop Ratio in [x:I32] read [] edit [] fx [] out I32\n'
            '  give (div 7 x)\nend\npub op Main in [] read [] edit [] fx [] out I32\n'
            '  give (Ratio 0)\nend\n', encoding='utf-8')
        self.call(4, 'run', 'Crash.sun')
        row, = self.rows()
        self.assertEqual(row['code'], 'SL-R002')
        self.assertEqual(row['source'], 'Crash.sun')
        self.assertEqual(row['line'], 3)
        self.assertGreater(row['column'], 0)
        self.assertEqual([s['function'] for s in row['trace']], ['Ratio', 'Main'])
        self.call(0, 'build', 'Crash.sun')
        self.call(4, '--steps', '1', 'exec', 'Crash.slb', 'Main')
        self.assertEqual(self.rows()[-1]['code'], 'SL-R003')
        self.assertIn('--steps', self.rows()[-1]['hint'])

    def test_compiler(self):
        bad = self.cwd / 'Bad.sun'
        bad.write_text('module Bad\npub op Main in [] read [] edit [] fx [] out I32\n  give true\nend\n')
        self.call(1, 'check', bad.name)
        row, = self.rows()
        self.assertEqual((row['category'], row['code'], row['line']), ('CHECK_ERROR', 'SL-T001', 3), row)
        bad.write_text('module Bad\nop Bad')
        self.call(1, 'build', bad.name)
        row = self.rows()[-1]
        self.assertEqual((row['category'], row['code'], row['line']), ('COMPILE_ERROR', 'SL-P001', 2), row)
        self.call(1, 'run', 'missing.sun')
        self.assertEqual(self.rows()[-1]['category'], 'IO_ERROR')

    def test_propagated_io(self):
        (self.cwd / 'App.sun').write_text(
            'module App\nuse std.fs as Fs\n'
            'pub proc Main in [] read [] edit [] fx [fs.read] out Result<Unit,IoError>\n'
            '  do\n    try contents:Bytes := (Fs.ReadAll ["absent.bin" 32] [] [])\n'
            '  give (tag Result<Unit,IoError> Ok unit)\nend\n')
        self.call(1, '--allow-read', '.', 'run', 'App.sun')
        row, = self.rows()
        self.assertEqual(row['category'], 'IO_ERROR', row)
        self.assertIn('absent.bin', row['message'])
        self.assertEqual((row['source'], row['line']), ('App.sun', 5), row)
        self.assertEqual(row['trace'][-1]['function'], 'Main')
        (self.cwd / 'absent.bin').write_bytes(b'data')
        self.call(0, '--allow-read', '.', 'run', 'App.sun')
        self.assertEqual(self.rows(), [row])

    def test_import(self):
        (self.cwd / 'App.sun').write_text(
            'module App\nuse Calc as C\npub op Main in [] read [] edit [] fx [] out I32\n'
            '  give (C.Ratio 0)\nend\n')
        lib = self.cwd / 'Calc.sun'
        lib.write_text('module Calc\npub op Ratio in [x:I32] read [] edit [] fx [] out I32\n'
                       '  give (div 7 x)\nend\n')
        self.call(4, 'run', 'App.sun')
        row, = self.rows()
        self.assertEqual((row['source'], row['line']), ('Calc.sun', 3), row)
        lib.write_text(lib.read_text().replace('(div 7 x)', 'false'))
        self.call(1, 'build', 'App.sun')
        row = self.rows()[-1]
        self.assertEqual((row['source'], row['line'], row['code']), ('Calc.sun', 3, 'SL-T001'), row)

    def test_exit_and_verify(self):
        (self.cwd / 'Exit.sun').write_text(
            'module Exit\npub op Main in [] read [] edit [] fx [] out I32 give 23 end\n')
        self.call(23, 'run', 'Exit.sun')
        row, = self.rows()
        self.assertEqual(row['code'], 'EXIT_STATUS')
        self.call(0, 'build', 'Exit.sun')
        self.call(0, 'exec', 'Exit.slb', 'Main')
        self.assertEqual(self.rows(), [row])
        (self.cwd / 'bad.slb').write_bytes(b'broken')
        self.call(3, 'verify', 'bad.slb')
        self.assertEqual(self.rows()[-1]['category'], 'VERIFY_ERROR')

    def test_grants(self):
        self.call(5, 'exec', ROOT / 'compiler_sun/driver.slb', 'Compile', 'a', 'b')
        self.assertIn('--allow-write', self.rows()[-1]['hint'])
        self.call(5, '--allow-write', '.', 'exec', ROOT / 'compiler_sun/driver.slb', 'Compile', 'a', 'b')
        self.assertIn('--allow-read', self.rows()[-1]['hint'])

    def test_no_overwrite(self):
        target = self.cwd / 'taken.slb'
        target.write_bytes(b'keep')
        self.call(1, 'build', 'Hello.sun', '-o', target.name)
        row, = self.rows()
        self.assertEqual((row['category'], row['code']), ('IO_ERROR', 'SL-C003'))
        self.assertEqual(target.read_bytes(), b'keep')

    def test_concurrent_append(self):
        names = [f'missing-{i}.slb' for i in range(8)]
        jobs = [subprocess.Popen([VM, 'verify', name], cwd=self.cwd,
                                 stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                for name in names]
        self.assertEqual([p.wait(timeout=30) for p in jobs], [3] * len(names))
        self.assertCountEqual([row['input'] for row in self.rows()], names)

    def test_no_redirect(self):
        self.logs.mkdir()
        target = self.cwd / 'protected'
        target.write_bytes(b'unchanged')
        os.link(target, self.logs / datetime.now().strftime('log_%Y-%m-%d.log'))
        self.call(5, 'run', 'Hello.sun')
        self.assertEqual(target.read_bytes(), b'unchanged')

    def test_unavailable_directory(self):
        self.logs.write_bytes(b'keep')
        self.assertIn(b'SL-F002', self.call(5, 'run', 'Hello.sun').stderr)
        self.assertEqual(self.logs.read_bytes(), b'keep')


if __name__ == '__main__':
    unittest.main(verbosity=2)
