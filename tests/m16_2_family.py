"""Private store, real packages, deterministic calendar and native launcher probes."""
import os
from pathlib import Path
import subprocess
import sys
import time
import unittest
from unittest.mock import patch

import m14_4_lifecycle as fixtures
import family
import library as lib

PIN = "739214"


class FamilyTests(unittest.TestCase):
    setUpClass = classmethod(fixtures.Lifecycle.setUpClass.__func__)
    pack = fixtures.Lifecycle.pack

    def setUp(self):
        fixtures.Lifecycle.setUp(self)
        self.store = lib.Library(self.home)
        self.policy = self.store.family
        self.policy.setup(PIN, "Őzike", 1)
        self.key = self.policy.read()["active"]

    def configure(self, action, **kwargs):
        self.policy.change(PIN, action, profile=self.key, **kwargs)

    def install(self, name="Copy"):
        self.pack(name)
        candidate = lib.inspect(self.path)
        self.store.install(self.path, candidate, pin=PIN)
        return self.store.scan()[0][0]

    def play(self, game):
        return self.store.manage("launch", game, game.permissions, profile=self.key)

    def test_pin_and_throttle(self):
        self.assertNotIn(chr(34) + PIN + chr(34), self.policy.path.read_text(encoding="utf-8"))
        for _ in range(5):
            with self.assertRaisesRegex(ValueError, "Hibás"):
                self.policy.change("000000", "limit", profile=self.key, minutes=100)
        fresh = family.Family(self.home)
        with self.assertRaisesRegex(ValueError, "Várj"):
            self.configure("limit", minutes=100)
        with patch.object(family.time, "time", return_value=fresh.read()["blocked"] + 1):
            self.configure("pin", new_pin="007835")
        with self.assertRaises(ValueError):
            self.configure("limit", minutes=100)
        fresh.change("007835", "limit", profile=self.key, minutes=0)
        self.assertEqual(fresh.read()["profiles"][self.key]["limit"], 0)

    def test_blocked_install_and_cli(self):
        self.pack("Copy")
        candidate = lib.inspect(self.path)
        for pin in (None, "123456"):
            with self.assertRaises(ValueError):
                self.store.install(self.path, candidate, pin=pin)
        proc = subprocess.run([sys.executable, fixtures.ROOT / "tools/sunapp.py",
                               "install", "--home", self.home, self.path],
                              capture_output=True, timeout=45)
        self.assertNotEqual(proc.returncode, 0)
        self.assertFalse(self.record.exists())
        self.store.install(self.path, candidate, pin=PIN)
        game = self.store.scan()[0][0]
        with self.assertRaises(ValueError):
            self.play(game)
        with self.assertRaises(ValueError):
            self.store.manage("remove", game)
        self.configure("allow", game=game)
        self.assertEqual(self.play(game), 0)
        self.configure("deny", game=game)
        with self.assertRaises(ValueError):
            self.play(game)

    def test_update_requires_approval_and_preserves_saves(self):
        game = self.install()
        self.configure("allow", game=game)
        self.assertEqual(self.play(game), 0)
        self.pack("Restore", "2.0.0")
        candidate = lib.inspect(self.path)
        with self.assertRaises(ValueError):
            self.store.install(self.path, candidate, game)
        self.store.install(self.path, candidate, game, pin=PIN)
        new = self.store.scan()[0][0]
        with self.assertRaises(ValueError):
            self.play(new)
        self.configure("allow", game=new)
        self.assertEqual(self.play(new), 0)
        self.store.manage("remove", new, pin=PIN)
        self.store.install(self.path, candidate, pin=PIN)
        with self.assertRaises(ValueError):
            self.play(self.store.scan()[0][0])

    def test_profiles_and_backups(self):
        game = self.install()
        self.configure("allow", game=game)
        self.assertEqual(self.play(game), 0)
        copy = self.root / "a.sunsave"
        with self.assertRaises(ValueError):
            self.store.save(game, "save:0", copy)
        self.store.save(game, "save:0", copy, pin=PIN)
        self.configure("add", name="Süni", minutes=5)
        second = self.policy.read()["active"]
        with self.assertRaises(ValueError):
            self.play(game)
        self.policy.change(PIN, "allow", profile=second, game=game)
        with self.assertRaises(ValueError):
            self.store.save(game, "save:0", self.root / "b.sunsave", pin=PIN)
        with self.assertRaises(ValueError):
            self.store.save(game, "save:0", copy, restore=True, pin=PIN)
        self.assertEqual(self.store.manage("launch", game, game.permissions, profile=second), 0)
        self.configure("switch")
        self.policy.change(PIN, "delete", profile=second)
        self.assertEqual(self.policy.read()["active"], self.key)
        with self.assertRaises(ValueError):
            self.configure("delete")

    def test_clock_and_reservation(self):
        game = self.install()
        self.configure("allow", game=game)
        with self.policy.access("launch") as session:
            with patch.object(family.time, "monotonic", side_effect=[100, 103.5]), \
                    patch.object(family.time, "mktime", return_value=time.time()+3600):
                with session.budget(game.identity, *game.reviewed, 120000) as ms:
                    self.assertEqual(ms, 60000)
                    self.assertEqual(self.policy.read()["profiles"][self.key]["used"], 60)
            self.assertEqual(session.p["used"], 4)
            with self.assertRaises(ValueError):
                with self.policy.locked():
                    pass
        day = family.today()
        child = self.policy.read()["profiles"][self.key]
        self.assertEqual(family.remaining(child), 56)
        with patch.object(family, "today", return_value=day+1):
            self.assertEqual(family.remaining(child), 60)
        with patch.object(family, "today", return_value=day-1):
            with self.assertRaises(ValueError):
                self.play(game)
        self.configure("limit", minutes=0)
        with self.assertRaises(ValueError):
            self.play(game)

    def test_forced_exit_and_concurrent_launch(self):
        game = self.install("Loop")
        self.configure("allow", game=game)
        d = self.policy.read()
        d["profiles"][self.key]["used"] = 55
        self.policy.write(d)
        cmd = [sys.executable, fixtures.ROOT / "tools/sunapp.py", "launch", "--home", self.home, "probe"]
        proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            end = time.monotonic() + 15
            while lib.life.control(self.record.parent, "status") != "running":
                self.assertIsNone(proc.poll())
                self.assertLess(time.monotonic(), end)
                time.sleep(.025)
            with self.assertRaises(ValueError):
                self.play(game)
        finally:
            if proc.poll() is None:
                proc.kill()
            proc.wait(timeout=10)
        self.assertEqual(self.policy.read()["profiles"][self.key]["used"], 60)
        with self.assertRaises(ValueError):
            self.play(game)
        # Allow the isolated VM to release its temporary working directory.
        time.sleep(1)

    def test_parent_toggle(self):
        game = self.install()
        self.configure("allow", game=game)
        with self.assertRaises(ValueError):
            self.policy.toggle("000000", enable=False)
        self.policy.toggle(PIN, enable=False)
        self.assertIsNone(self.policy.read())
        self.assertTrue(self.policy.inactive())
        with self.assertRaises(ValueError):
            self.policy.setup("888888", "Más", 20)
        with self.assertRaises(ValueError):
            self.policy.toggle("222222", enable=True)
        self.assertEqual(self.store.manage("launch", game, game.permissions), 0)
        self.policy.toggle(PIN, enable=True)
        self.assertEqual(self.policy.read()["active"], self.key)
        self.assertEqual(self.play(game), 0)

    def test_real_cutoff(self):
        game = self.install("Loop")
        self.configure("allow", game=game)
        d = self.policy.read()
        d["profiles"][self.key]["used"] = 59
        self.policy.write(d)
        start = time.monotonic()
        self.assertNotEqual(self.play(game), 0)
        self.assertLess(time.monotonic()-start, 12)
        self.assertEqual(self.policy.read()["profiles"][self.key]["used"], 60)
        with self.assertRaises(ValueError):
            self.play(game)

    def test_corruption(self):
        game = self.install()
        self.policy.path.write_bytes(b"{}")
        with self.assertRaises(ValueError):
            self.play(game)
        self.policy.path.unlink()
        with self.assertRaises(FileNotFoundError):
            self.store.manage("remove", game)
        self.assertTrue(self.record.exists())

    @unittest.skipUnless(sys.platform == "win32", "Native Windows")
    def test_family_window(self):
        import console_library as gui
        root = gui.tk.Tk()
        ui = gui.Manager(root, self.home)
        self.addCleanup(root.destroy)
        self.addCleanup(ui.pool.shutdown)
        errors = []

        def wait():
            until = time.monotonic() + 20
            while ui.busy and time.monotonic() < until:
                root.update()
                time.sleep(.02)
            root.update()
            self.assertFalse(ui.busy)
            self.assertFalse(errors, errors)

        with patch.object(gui.messagebox, "showerror", side_effect=lambda *a, **k: errors.append(a)), \
                patch.object(gui.filedialog, "askopenfilename", return_value=str(self.path)), \
                patch.object(ui, "ask", return_value=True), patch.object(ui, "pin", return_value=PIN):
            wait()
            self.pack("Copy")
            ui.install()
            wait()
            self.assertFalse(ui.allowed(ui.selected()))
            ui.settings()
            root.update()
            dialog = next(w for w in root.winfo_children() if isinstance(w, gui.tk.Toplevel))
            next(w for w in dialog.winfo_children() if isinstance(w, gui.tk.Button)
                 and w["text"] == "Játék engedélyezése").invoke()
            wait()
            self.assertTrue(ui.allowed(ui.selected()))
            ui.launch()
            wait()
            charged = ui.policy["profiles"][self.key]["used"]
            self.assertGreater(charged, 0)
            # Exercise the simultaneous game-exit and stop-button callbacks.
            self.m["permissions"] = []
            self.m["assets"] = {}
            self.pack("Loop", "2.0.0")
            ui.install(True)
            wait()
            self.assertFalse(ui.allowed(ui.selected()))
            self.configure("allow", game=ui.selected())
            ui.refresh()
            wait()
            ui.launch()
            until = time.monotonic() + 10
            while lib.life.control(self.record.parent, "status") != "running":
                root.update()
                self.assertLess(time.monotonic(), until)
                time.sleep(.025)
            ui.control("stop")
            wait()
            self.assertFalse(ui.controlling)
            self.assertGreater(ui.policy["profiles"][self.key]["used"], charged)

    @unittest.skipUnless(sys.platform == "win32", "Native Windows")
    def test_raw_launcher(self):
        import ctypes as c
        u = c.WinDLL("user32")
        u.FindWindowW.restype = c.c_void_p
        (self.root / ".sunless/apps/family").mkdir(parents=True)
        proc = subprocess.Popen([fixtures.ROOT / "sunlessconsole.exe"], env=dict(os.environ, USERPROFILE=str(self.root)))
        def wait(state):
            until = time.monotonic()+10
            while time.monotonic() < until:
                h = c.c_void_p(u.FindWindowW("SunlessApps", "SUNLESS APPS LAUNCHER  |  " + state))
                pid = c.c_uint()
                if h.value:
                    u.GetWindowThreadProcessId(h, c.byref(pid))
                    if pid.value == proc.pid:
                        return h
                time.sleep(.025)
            self.fail(state)
        try:
            for key in (13, 49, 67):
                h = wait("Ready")
                u.PostMessageW(h, 256, key, 0)
                wait("Error")
                u.PostMessageW(h, 256, 82, 0)
            u.PostMessageW(wait("Ready"), 256, 27, 0)
            self.assertEqual(proc.wait(timeout=5), 0)
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()


if __name__ == "__main__":
    unittest.main(verbosity=2)
