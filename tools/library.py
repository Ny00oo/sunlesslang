"""Offline console library. No network, shell commands or persistent grants."""
from dataclasses import dataclass
import hashlib
import os
from pathlib import Path
import re
import subprocess
import tempfile
from types import SimpleNamespace

import interchange as io
import lifecycle as life
from family import Family
import sunapp as pkg

SLOTS = tuple("save:" + str(i) for i in range(4))
MAGIC = b"SUNSAVE1"


@dataclass(frozen=True)
class Game:
    identity: str
    title: str
    version: str
    author: str
    permissions: tuple
    checksum: str
    scope: str = ""

    @property
    def reviewed(self):
        return self.scope, self.checksum


def entry(m, checksum, scope=""):
    return Game(m["id"], m["title"], m["version"], m["author"],
                tuple(m["permissions"]), checksum, scope)


def local(path, suffix):
    path = Path(path).absolute()
    pkg.require(path.suffix.lower() == suffix, "invalid file extension")
    if os.name == "nt":
        import ctypes
        pkg.require(re.fullmatch(r"[a-zA-Z]:", path.drive), "select local media")
        pkg.require(ctypes.windll.kernel32.GetDriveTypeW(path.anchor) in (2, 3, 5, 6),
                    "select local media")
    return io.checked_path(path)


def inspect(path):
    data = io.read_file(local(path, ".sunapp"), life.MAX_PACKAGE)
    m, checksum, _, _ = pkg.snapshot(data)
    return entry(m, checksum)


class Library:
    def __init__(self, home):
        self.home = life.directory(Path(home))
        self.family = Family(self.home)

    def folder(self, identity):
        pkg.require(re.fullmatch("[a-z0-9_-]{1,30}", identity), "invalid id")
        path = self.home / ("app-" + identity)
        pkg.require(path.exists(), "missing game")
        return life.directory(path)

    def scan(self):
        games, broken = [], []
        for path in sorted(self.home.glob("app-*")):
            try:
                folder = self.folder(path.name[4:])
                if os.path.lexists(folder / "installed"):
                    scope, m, checksum, _, _ = life.installed(folder, path.name[4:])
                    games.append(entry(m, checksum, scope))
            except (OSError, ValueError, subprocess.SubprocessError, RecursionError):
                broken.append(path.name)
        return games, broken

    def install(self, path, candidate, previous=None, *, pin=None):
        pkg.require(not previous or previous.identity == candidate.identity, "wrong game")
        args = SimpleNamespace(command="update" if previous else "install",
                               id=candidate.identity, package=local(path, ".sunapp"),
                               expect_sha256=candidate.checksum, home=self.home)
        return life.run(args, expected_current=previous.reviewed if previous else None, pin=pin)

    def manage(self, action, game, grants=(), *, pin=None, profile=None):
        pkg.require(action in ("launch", "remove"), "invalid operation")
        args = SimpleNamespace(command=action, home=self.home, id=game.identity, grant=list(grants))
        return life.run(args, expected_current=game.reviewed, pin=pin, profile=profile)

    def save(self, game, slot, path, *, restore=False, replace=False, pin=None, profile=None):
        pkg.require(slot in SLOTS, "invalid slot")
        path = local(path, ".sunsave")
        pkg.require(not path.is_relative_to(self.home), "select a file outside the store")
        folder = self.folder(game.identity)
        with life.lock(folder / "app.lock") as idle:
            pkg.require(idle, "game is busy")
            with self.family.access("save", pin, profile) as family:
                return self._transfer(game, slot, path, folder, restore, replace, family)

    def _transfer(self, game, slot, path, folder, restore, replace, family):
        scope, m, checksum, _, _ = life.installed(folder, game.identity)
        pkg.require((scope, checksum) == game.reviewed, "installation changed")
        need = "fs.read" if restore else "fs.write"
        pkg.require(need in m["permissions"], "missing " + need)
        root = life.directory(folder / "saves")
        args = [pkg.VM, "--save-root", root, "--save-app", family.saves(scope) if family else scope]
        # 60-byte header keeps the largest possible VM slot within 8 MiB.
        owner = family.key + "/" if family else ""
        tag = MAGIC + hashlib.sha256((owner + game.identity + "/" + slot).encode()).digest()[:20]
        data = None
        if restore:
            raw = io.read_file(path, io.MAX_FILE)
            data = raw[60:]
            pkg.require(raw[:28] == tag and raw[28:60] == hashlib.sha256(tag + data).digest(),
                        "invalid backup, game or slot")
            args += ["slot-replace" if replace else "slot-create", slot, str(len(data))]
        else:
            args += ["slot-get", slot]
        with tempfile.TemporaryDirectory(dir=folder) as temp:
            result = subprocess.run(args, input=data, capture_output=True, timeout=30, cwd=temp)
        pkg.require(not result.returncode, "check slot occupancy, integrity and quota")
        if not restore:
            data = result.stdout
            pkg.require(len(data) <= io.MAX_SLOT, "slot too large")
            io.publish(path, tag + hashlib.sha256(tag + data).digest() + data)
        return len(data)
