"""Run with py -3 tests/m11_0_sunlessapps.py after mingw32-make windows."""
import ctypes
import json
import os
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
        self.launcher(GUI, False)

    def test_console_launcher(self):
        self.launcher(ROOT / 'sunlessconsole.exe', True)

    def launcher(self, binary_path, fullscreen):
        from ctypes.wintypes import RECT
        self.assertTrue(binary_path.is_file())
        user = ctypes.WinDLL('user32')
        user.SetProcessDPIAware()
        user.FindWindowW.restype = ctypes.c_void_p
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for binary in (binary_path, CLI):
                shutil.copy2(binary, root)
            folder = root / 'sunapps'
            folder.mkdir()
            (folder / 'A test & 1.sun').write_text(
                '// Title: Demo\n// Description: Smoke\nmodule Demo\n'
                'pub proc Main in [] read [] edit [] fx [] out I32 do give 0 end\n', encoding='utf-8')
            if fullscreen:
                (folder / 'A test & 1.sun').rename(root / 'demo.sun')
            proc = subprocess.Popen([root / binary_path.name], cwd=ROOT,
                                    env=dict(os.environ, USERPROFILE=str(root)))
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

                def bounds():
                    r = RECT()
                    self.assertTrue(user.GetWindowRect(h, ctypes.byref(r)))
                    return r.left, r.top, r.right, r.bottom

                def mode(full):
                    for _ in range(100):
                        if bool(user.GetWindowLongW(h, -16) & 0x80000000) == full:
                            user.SendMessageW(h, 0, 0, 0)
                            return bounds()
                        time.sleep(.02)
                    self.fail('F11 mode change timed out')

                original = mode(fullscreen)
                key(0x7A)
                alternate = mode(not fullscreen)
                key(0x7A)
                self.assertEqual(mode(fullscreen), original)
                if fullscreen:
                    class Info(ctypes.Structure):
                        _fields_ = [('size', ctypes.c_ulong), ('monitor', RECT),
                                    ('work', RECT), ('flags', ctypes.c_ulong)]
                    info = Info()
                    info.size = ctypes.sizeof(info)
                    user.MonitorFromWindow.restype = ctypes.c_void_p
                    monitor = ctypes.c_void_p(user.MonitorFromWindow(h, 2))
                    self.assertTrue(user.GetMonitorInfoW(monitor, ctypes.byref(info)))
                    m = info.monitor
                    self.assertEqual(original, (m.left, m.top, m.right, m.bottom))
                    self.assertNotEqual(alternate, original)
                    key(13)
                    wait('Ready')
                    (root / 'demo.sun').rename(folder / 'A test & 1.sun')
                    key(ord('R'))
                    user.SendMessageW(h, 0, 0, 0)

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
                if fullscreen:
                    # Scroll backwards across the page boundary to the last entry.
                    for index in range(8):
                        (folder / f'Menu{index}.sun').write_text('module Invalid\npub proc Main in [')
                    key(ord('R'))
                    wait('Ready')
                    self.assertTrue(user.PostMessageW(h, 0x20A, 120 << 16, 0))
                    wait('Selected')
                    key(ord('C'))
                    wait('Error')
                    key(40)
                    wait('Selected')
                    key(13)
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
                            if fullscreen:
                                r = RECT()
                                self.assertTrue(user.GetClientRect(h, ctypes.byref(r)))
                                scale = min(r.right / 840, r.bottom / 560)
                                x = round(max(0, (r.right - 1200 * scale) / 2) + x * scale)
                                y = round((r.bottom - 560 * scale) / 2 + y * scale)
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
                    self.assertEqual(mode(fullscreen), original)
                key(27)
                self.assertEqual(proc.wait(timeout=5), 0)
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()


if __name__ == '__main__':
    unittest.main(verbosity=2)
