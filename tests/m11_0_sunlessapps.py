"""Run with py -3 tests/m11_0_sunlessapps.py after mingw32-make windows."""
import ctypes
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / 'sunless.exe'
GUI = ROOT / 'sunlessapps.exe'

PROBE = """module Probe
use std.fs as Fs

pub proc Names in [dir:Text] read [] edit [] fx [fs.read] out Result<List<Text>,IoError>
  do
    run names:Result<List<Text>,IoError> := (Fs.ListDir [(take dir)] [] [])
  give (take names)
end

pub proc First in [dir:Text] read [] edit [] fx [fs.read] out Result<Text,IoError>
  do
    try names:List<Text> := (Fs.ListDir [(take dir)] [] [])
    run item:Result<Text,IoError> := (Fs.NameAt [0] [names] [])
  give (take item)
end
"""


class Apps(unittest.TestCase):
    def call(self, *args, cwd=ROOT, status=0):
        p = subprocess.run([CLI, *args], cwd=cwd, capture_output=True, timeout=60)
        self.assertEqual(p.returncode, status, (args, p.stdout, p.stderr))
        return p

    def test_examples(self):
        apps = sorted((ROOT / 'sunapps').glob('*.sun'))
        self.assertGreaterEqual(len(apps), 2)
        for app in apps:
            with self.subTest(name=app.name):
                self.call('check', app.relative_to(ROOT))

    def test_directory_capability(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'Probe.sun').write_text(PROBE, encoding='utf-8')
            folder = root / 'allowed'
            (folder / 'empty').mkdir(parents=True)
            (folder / 'nested').mkdir()
            (folder / 'nested' / 'a').touch()
            (folder / 'z.sun').touch()
            (folder / 'A.txt').touch()
            (folder / 'árvíz').touch()
            self.call('build', 'Probe.sun', cwd=root)
            cmd = ('exec', 'Probe.slb')
            denied = self.call(*cmd, 'Names', '.', cwd=root, status=5)
            self.assertIn(b'SL-F002', denied.stderr)

            def read(name, fn='Names'):
                return json.loads(self.call('--allow-read', 'allowed', *cmd, fn, name, cwd=root).stdout)

            self.assertEqual(read('.'), {'tag': 'Ok', 'values': [['A.txt', 'z.sun', 'árvíz']]})
            self.assertEqual(read('.', 'First'), {'tag': 'Ok', 'values': ['A.txt']})
            self.assertEqual(read('nested')['values'], [['a']])
            self.assertEqual(read('empty')['values'], [[]])
            self.assertEqual(read('empty', 'First')['tag'], 'Err')
            for bad in ('..', '../allowed', 'nested/..', 'nested\\a', 'C:', '/tmp', 'z.sun', 'absent'):
                self.assertEqual(read(bad)['tag'], 'Err', bad)
            subprocess.run(['cmd', '/c', 'mklink', '/J', 'allowed\\escape', '..'],
                           cwd=root, check=True, capture_output=True)
            try:
                self.assertEqual(read('escape')['tag'], 'Err')
            finally:
                (folder / 'escape').rmdir()

    def test_native_launcher(self):
        self.assertTrue(GUI.is_file())
        user = ctypes.WinDLL('user32')
        user.FindWindowW.restype = ctypes.c_void_p
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for binary in (GUI, CLI):
                shutil.copy2(binary, root)
            folder = root / 'sunapps'
            folder.mkdir()
            (folder / 'A test & 1.sun').write_text(
                '// Title: Demo\n// Description: Smoke\nmodule Demo\n'
                'pub proc Main in [] read [] edit [] fx [] out I32 do give 0 end\n', encoding='utf-8')
            proc = subprocess.Popen([root / GUI.name], cwd=ROOT)
            try:
                def wait(state):
                    caption = 'SUNLESS APPS LAUNCHER  |  ' + state
                    until = time.monotonic() + 30
                    while time.monotonic() < until and proc.poll() is None:
                        hwnd = ctypes.c_void_p(user.FindWindowW('SunlessApps', caption))
                        if hwnd.value:
                            pid = ctypes.c_ulong()
                            user.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
                            if pid.value == proc.pid and user.IsWindowVisible(hwnd):
                                return hwnd
                        time.sleep(.05)
                    self.fail((state, proc.poll(), [p.read_text(encoding='utf-8')[-900:]
                                                  for p in (root/'error').glob('*.log')]))

                h = wait('Ready')

                def key(vk):
                    self.assertTrue(user.PostMessageW(h, 0x100, vk, 0))

                key(ord('C'))
                wait('Check passed')
                key(13)
                wait('Finished')
                (folder / 'Broken.sun').write_text('module Broken\npub proc Main in [', encoding='utf-8')
                key(ord('R'))
                wait('Ready')
                key(40)
                wait('Selected')
                key(ord('C'))
                wait('Error')
                key(ord('1'))
                wait('Finished')
                # Replace fixtures with the actual bundled games. Run the first
                # by number and the second by clicking its row and Run App.
                for path in folder.glob('*.sun'):
                    path.unlink()
                for path in (ROOT / 'sunapps').glob('*.sun'):
                    shutil.copy2(path, folder)
                key(ord('R'))
                wait('Ready')
                for i in range(2):
                    if i == 0:
                        key(ord('1'))
                    else:
                        for x, y in ((95, 173), (90, 490)):
                            self.assertTrue(user.PostMessageW(h, 0x201, 1, (y << 16) | x))
                    wait('Running')
                    for _ in range(300):
                        game = ctypes.c_void_p(user.FindWindowW('SunlessGfxClass', None))
                        if game.value and user.IsWindowVisible(game):
                            pid = ctypes.c_ulong()
                            user.GetWindowThreadProcessId(game, ctypes.byref(pid))
                            # Never close a different Sunless session.
                            children = subprocess.check_output([
                                'powershell.exe', '-NoProfile', '-Command',
                                f'(Get-CimInstance Win32_Process -Filter "ParentProcessId={proc.pid}").ProcessId'])
                            if str(pid.value).encode() in children.split():
                                break
                        time.sleep(.05)
                    else:
                        self.fail('No visible game window for the launcher child')
                    self.assertTrue(user.PostMessageW(game, 0x10, 0, 0))
                    wait('Finished')
                key(27)
                self.assertEqual(proc.wait(timeout=5), 0)
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()


if __name__ == '__main__':
    unittest.main(verbosity=2)
