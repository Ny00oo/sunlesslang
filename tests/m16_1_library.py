"""Offline library integration, real packages and VM slots in private temp stores."""
from pathlib import Path
import sys
import time
import unittest
from unittest.mock import patch

import m14_4_lifecycle as fixtures
import library as lib


class LibraryTests(unittest.TestCase):
    setUpClass = classmethod(fixtures.Lifecycle.setUpClass.__func__)
    pack = fixtures.Lifecycle.pack

    def setUp(self):
        fixtures.Lifecycle.setUp(self)
        self.store = lib.Library(self.home)
        self.backup = self.root / "mentés.sunsave"

    def install(self):
        self.pack("Copy")
        candidate = lib.inspect(self.path)
        self.store.install(self.path, candidate)
        game, = self.store.scan()[0]
        self.assertEqual(game.checksum, candidate.checksum)
        return game

    def play(self, game):
        self.assertEqual(self.store.manage("launch", game, game.permissions), 0)

    def test_review_and_update(self):
        game = self.install()
        with self.assertRaises(ValueError):
            self.store.manage("launch", game)
        self.play(game)
        self.pack("Restore", "2.0.0")
        new = lib.inspect(self.path)
        self.store.install(self.path, new, game)
        current, = self.store.scan()[0]
        self.assertEqual(current.checksum, new.checksum)
        self.assertEqual(current.scope, game.scope)
        with self.assertRaises(ValueError):
            self.store.manage("remove", game)
        with self.assertRaises(ValueError):
            self.store.install(self.path, new, current)
        self.play(current)
        self.assertEqual(self.store.save(current, "save:1", self.backup), 7)
        self.assertEqual(self.backup.read_bytes()[60:], b"persist")

    def test_reinstall(self):
        game = self.install()
        self.play(game)
        self.store.save(game, "save:0", self.backup)
        self.store.manage("remove", game)
        self.assertEqual(self.store.scan(), ([], []))
        new = self.install()
        self.assertNotEqual(new.scope, game.scope)
        with self.assertRaises(ValueError):
            self.store.manage("remove", game)
        with self.assertRaises(ValueError):
            self.store.save(new, "save:0", self.root / "absent.sunsave")
        self.store.save(new, "save:0", self.backup, restore=True)
        other = self.root / "second.sunsave"
        self.store.save(new, "save:0", other)
        self.assertEqual(self.backup.read_bytes(), other.read_bytes())

    def test_bad_backup(self):
        game = self.install()
        self.play(game)
        self.store.save(game, "save:0", self.backup)
        for slot in ("save:1", "save:4", "save:0"):
            with self.assertRaises(ValueError):
                self.store.save(game, slot, self.backup, restore=True)
        with self.assertRaises(ValueError):
            self.store.save(game, "save:0", self.backup)
        with self.assertRaises(ValueError):
            self.store.save(game, "save:0", self.home / "unsafe.sunsave")
        self.backup.write_bytes(self.backup.read_bytes()[:-1])
        with self.assertRaises(ValueError):
            self.store.save(game, "save:0", self.backup, restore=True, replace=True)
        other = self.root / "intact.sunsave"
        self.store.save(game, "save:0", other)
        self.assertEqual(other.read_bytes()[60:], b"persist")

    def test_binary_and_identity(self):
        self.pack("Copy")
        data = bytes(range(32))
        (self.root / "assets/data.bin").write_bytes(data)
        self.path.write_bytes(lib.pkg.build(self.root / "app.json"))
        self.store.install(self.path, lib.inspect(self.path))
        game, = self.store.scan()[0]
        self.play(game)
        self.store.save(game, "save:0", self.backup)
        self.assertEqual(self.backup.read_bytes()[60:], data)
        self.store.save(game, "save:0", self.backup, restore=True, replace=True)
        self.m["id"] = "other"
        other = self.install_other()
        with self.assertRaises(ValueError):
            self.store.save(other, "save:0", self.backup, restore=True)

    def install_other(self):
        self.pack("Copy")
        self.store.install(self.path, lib.inspect(self.path))
        return next(g for g in self.store.scan()[0] if g.identity == "other")

    def test_stale_media_and_broken_game(self):
        self.pack("Copy")
        original = lib.inspect(self.path)
        self.pack("Restore", "2.0.0")
        with self.assertRaises(ValueError):
            self.store.install(self.path, original)
        self.assertEqual(self.store.scan(), ([], []))
        self.store.install(self.path, lib.inspect(self.path))
        self.record.write_bytes(b"bad")
        self.m["id"] = "other"
        self.install_other()
        games, broken = self.store.scan()
        self.assertEqual([g.identity for g in games], ["other"])
        self.assertEqual(broken, ["app-probe"])

    def test_request_race(self):
        path = self.root / "request"
        with patch.object(lib.pkg, "read_file", side_effect=[PermissionError(), b'{"state":"running"}']):
            self.assertEqual(lib.life.read_state(self.root)["state"], "running")
        raw = lib.pkg.encode(["owner", "token", "resume"])
        with patch.object(lib.pkg, "read_file", side_effect=[PermissionError(), raw]):
            self.assertEqual(lib.life.read_metadata(path, 256)[2], "resume")
        with patch.object(lib.pkg, "read_file", side_effect=[PermissionError(), FileNotFoundError()]):
            with self.assertRaises(FileNotFoundError):
                lib.life.read_metadata(path, 256)
        with patch.object(lib.pkg, "read_file", side_effect=PermissionError()) as read:
            with self.assertRaises(PermissionError):
                lib.life.read_metadata(path, 256)
            self.assertEqual(read.call_count, 6)

    def test_live_session(self):
        from concurrent.futures import ThreadPoolExecutor
        self.pack("Loop")
        self.store.install(self.path, lib.inspect(self.path))
        game, = self.store.scan()[0]
        folder = self.record.parent
        with ThreadPoolExecutor(max_workers=1) as pool:
            result = pool.submit(self.store.manage, "launch", game)
            try:
                until = time.monotonic() + 30
                while lib.life.control(folder, "status") != "running":
                    self.assertFalse(result.done())
                    self.assertLess(time.monotonic(), until)
                    time.sleep(.05)
                self.assertEqual(lib.life.control(folder, "suspend"), "suspended")
                with self.assertRaises(ValueError):
                    self.store.manage("remove", game)
                self.assertEqual(lib.life.control(folder, "resume"), "running")
            finally:
                if not result.done():
                    lib.life.control(folder, "stop")
            self.assertEqual(result.result(timeout=10), 0)

    def test_busy(self):
        game = self.install()
        with lib.life.lock(self.record.parent / "app.lock") as locked:
            self.assertTrue(locked)
            with self.assertRaises(ValueError):
                self.store.manage("remove", game)
            with self.assertRaises(ValueError):
                self.store.save(game, "save:0", self.backup)

    @unittest.skipUnless(sys.platform == "win32", "Windows GUI")
    def test_window(self):
        import console_library as gui
        root = gui.tk.Tk()
        ui = gui.Manager(root, self.home)
        self.addCleanup(root.destroy)
        self.addCleanup(ui.pool.shutdown)
        def wait():
            end = time.monotonic() + 15
            while ui.busy and time.monotonic() < end:
                root.update()
                time.sleep(.02)
            self.assertFalse(ui.busy)
        with patch.object(gui.messagebox, "showerror", side_effect=AssertionError), \
                patch.object(gui.filedialog, "askopenfilename", return_value=str(self.path)), \
                patch.object(ui, "ask", return_value=False) as ask:
            wait()
            self.pack("Copy")
            ui.install()
            wait()
            self.assertFalse(ui.games)
            ask.return_value = True
            ui.install()
            wait()
            self.assertEqual(ui.selected().identity, "probe")
            ask.return_value = False
            ui.launch()
            self.assertFalse(ui.busy)
            ask.return_value = True
            ui.launch()
            wait()
            self.assertEqual(ui.note.get(), "Játék vége.")
            ui.remove()
            wait()
            self.assertFalse(ui.games)


if __name__ == "__main__":
    unittest.main(verbosity=2)
