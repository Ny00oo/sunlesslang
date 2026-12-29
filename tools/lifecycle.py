"""Per-user installation store and foreground supervisor for verified SUNAPP1 bytes."""
from contextlib import contextmanager, nullcontext
import json
import os
from pathlib import Path
import queue
import re
import secrets
import stat
import subprocess
import sys
import tempfile
import threading
import time

import sunapp as pkg

MAX_PACKAGE = pkg.HEADER.size + pkg.MAX_MANIFEST + pkg.MAX_DATA + 32
ACTIONS = {"suspend": ("running", b"P", "suspended"),
           "resume": ("suspended", b"R", "running"),
           "stop": (None, b"X", "stopped")}


def directory(path, *, create=True):
    if create:
        path.mkdir(mode=0o700, parents=True, exist_ok=True)
    info = path.lstat()
    pkg.require(stat.S_ISDIR(info.st_mode) and not getattr(info, "st_file_attributes", 0) & 1024,
                "invalid application directory")
    if os.name != "nt":
        pkg.require(info.st_uid == os.getuid() and not info.st_mode & 0o022, "unsafe directory")
    return path.resolve()


def atomic(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        tmp = Path(stream.name)
        try:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
            stream.close()
            # Windows readers may briefly hold the prior state without delete sharing.
            for attempt in range(20):
                try:
                    os.replace(tmp, path)
                    break
                except PermissionError:
                    if attempt == 19:
                        raise
                    time.sleep(.01)
        finally:
            stream.close()
            tmp.unlink(missing_ok=True)


@contextmanager
def lock(path, create=True):
    # The OS releases this lock even when the supervisor is terminated.
    if os.path.lexists(path):
        info = path.lstat()
        pkg.require(stat.S_ISREG(info.st_mode) and not getattr(info, "st_file_attributes", 0) & 1024,
                    "invalid lock")
    try:
        handle = path.open("a+b" if create else "r+b")
    except FileNotFoundError:
        if create:
            raise
        yield True
        return
    with handle as stream:
        stream.seek(0)
        try:
            if os.name == "nt":
                import msvcrt
                msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(stream, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            yield False
        else:
            yield True


def version(m):
    return tuple(map(int, m["version"].split(".")))


def installed(folder, app_id):
    record = pkg.read_file(folder / "installed", MAX_PACKAGE + 62)
    scope = record[:30].decode("ascii")
    pkg.require(re.fullmatch("[a-f0-9]{30}", scope), "invalid save scope")
    raw = record[62:]
    m, checksum, code, assets = pkg.snapshot(raw, record[30:62].hex())
    pkg.require(m["id"] == app_id, "wrong application identity")
    return scope, m, checksum, code, assets


def command_line(m, scope, assets, saves):
    # A Windows job imposes an independent outer deadline. No arbitrary host writes.
    limits = m["limits"]
    if os.name == "nt":
        args = [pkg.ROOT / "sunless.exe", "--isolate-ms", str(limits["timeout_ms"] + 1000)]
    else:
        args = [pkg.VM]
    args.extend(["--require-api", m["api"], "--control", "pipe"])
    for key in pkg.LIMITS:
        args.extend(["--" + key.replace("_", "-"), str(limits[key])])
    perms = m["permissions"]
    if "console.write" in perms:
        args.extend(["--allow", "console.write"])
    if "fs.read" in perms:
        args.extend(["--allow-read", assets])
    if "fs.write" in perms or "fs.read" in perms:
        args.extend(["--save-root", saves, "--save-app", scope])
    return args + ["exec", "main.slb", "Main"]


def report(folder, session, state, ack=""):
    atomic(folder / "state", pkg.encode({"session": session, "state": state, "ack": ack}))


def metadata_io(operation):
    # Windows can briefly deny open or unlink during atomic publication of
    # state or removal of an acknowledged request.
    for attempt in range(6):
        try:
            return operation()
        except PermissionError:
            if attempt == 5:
                raise
            time.sleep(.01)


def read_metadata(path, limit):
    def read():
        return pkg.read_file(path, limit)
    try:
        raw = metadata_io(read)
    except ValueError:
        # Atomic replacement between lstat and open can change the length.
        # Repeat all file checks once, never retry malformed JSON.
        raw = metadata_io(read)
    return pkg.decode(raw)


def read_state(folder):
    try:
        return read_metadata(folder / "state", 512)
    except FileNotFoundError:
        return {"session": "", "state": "starting", "ack": ""}


def control(folder, action):
    with lock(folder / "control.lock") as available:
        pkg.require(available, "another control request is in progress")
        # A probe must never occupy the install/launch lock. Publish state only
        # after claiming the session lock, so early status queries don't race startup.
        current = read_state(folder)
        if not current["session"]:
            pkg.require(action == "status", "application is not running")
            return "stopped" if (folder / "installed").exists() else "absent"
        pkg.require(re.fullmatch("[a-f0-9]{32}", current["session"]), "invalid session")
        with lock(folder / ("session-" + current["session"]), create=False) as idle:
            if idle:
                pkg.require(action == "status", "application is not running")
                return "stopped" if (folder / "installed").exists() else "absent"
            if action == "status":
                return current["state"]
            needed, _, target = ACTIONS[action]
            pkg.require(current["state"] in ("running", "suspended") and
                        (not needed or current["state"] == needed), "invalid transition")
            token = secrets.token_hex(16)
            request = folder / "request"
            atomic(request, pkg.encode([current["session"], token, action]))
            try:
                until = time.monotonic() + 6
                while time.monotonic() < until:
                    state = read_state(folder)
                    if state["ack"] == token and state["state"] == target:
                        return target
                    pkg.require(state["session"] == current["session"], "session ended")
                    time.sleep(.025)
                raise ValueError("control acknowledgement timed out")
            finally:
                metadata_io(lambda: request.unlink(missing_ok=True))


def messages(stream, events):
    for line in iter(stream.readline, b""):
        if line.strip() in (b"SUNAPP running", b"SUNAPP suspended"):
            events.put(line.split()[1].decode("ascii"))
        else:
            sys.stderr.buffer.write(line)
            sys.stderr.buffer.flush()


def supervise(folder, work, args, timeout, hard=False):
    session = secrets.token_hex(16)
    marker = folder / ("session-" + session)
    try:
        with lock(marker) as available:
            pkg.require(available, "session busy")
            return monitor(folder, work, args, timeout, session, hard)
    finally:
        try:
            marker.unlink(missing_ok=True)
        except PermissionError:
            pass  # A concurrent Windows status reader can briefly pin this unique marker.


def monitor(folder, work, args, timeout, session, hard=False):
    report(folder, session, "starting")
    events = queue.Queue()
    pending = ""
    stopping = False
    state = "starting"
    deadline = time.monotonic() + timeout / 1000 + (0 if hard else 2)
    with subprocess.Popen(args, cwd=work, stdin=subprocess.PIPE, stderr=subprocess.PIPE) as child:
        reader = threading.Thread(target=messages, args=(child.stderr, events), daemon=True)
        try:
            reader.start()
            while child.poll() is None:
                if time.monotonic() >= deadline:
                    child.kill()
                    break
                try:
                    state = events.get(timeout=.025)
                    report(folder, session, state, pending)
                    pending = ""
                except queue.Empty:
                    pass
                if pending or stopping:
                    continue
                try:
                    owner, token, action = read_metadata(folder / "request", 256)
                except FileNotFoundError:
                    continue
                if owner != session or token == read_state(folder)["ack"]:
                    continue
                needed, command, _ = ACTIONS[action]
                if needed and needed != state:
                    continue
                pending = token
                stopping = action == "stop"
                if stopping:
                    deadline = min(deadline, time.monotonic() + 2)
                try:
                    child.stdin.write(command)
                    child.stdin.flush()
                except BrokenPipeError:
                    break
            result = child.wait(timeout=4)
            reader.join(timeout=2)
        finally:
            if child.poll() is None:
                child.kill()
                child.wait()
    report(folder, session, "stopped", pending if stopping else "")
    return 0 if stopping else result


def launch(folder, app_id, grants, reviewed=None, family=None):
    scope, m, checksum, code, blobs = reviewed or installed(folder, app_id)
    pkg.require(sorted(grants) == m["permissions"], "explicit grants must match " + str(m["permissions"]))
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        work = Path(temp)
        assets = directory(work / "assets")
        (work / "main.slb").write_bytes(code)
        for name, blob in blobs.items():
            dest = assets / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            with dest.open("xb") as stream:
                stream.write(blob)
        saves = directory(folder / "saves")
        timeout = m["limits"]["timeout_ms"]
        budget = family.budget(app_id, scope, checksum, timeout) if family else nullcontext(timeout)
        with budget as duration:
            if family:
                scope = family.saves(scope)
                m = dict(m, limits=dict(m["limits"], timeout_ms=duration))
            return supervise(folder, work, command_line(m, scope, assets, saves), duration, bool(family))


def register(commands):
    for name in ("install", "update", "launch", "status", "suspend", "resume", "stop", "remove", "list", "import", "export"):
        sub = commands.add_parser(name)
        sub.add_argument("--home", type=Path, default=Path.home() / ".sunless" / "apps")
        if name not in ("list", "install"):
            sub.add_argument("id")
        if name in ("install", "update"):
            sub.add_argument("package", type=Path)
            sub.add_argument("--expect-sha256")
        if name in ("import", "export"):
            sub.add_argument("slot", choices=["save:" + str(i) for i in range(4)])
            sub.add_argument("file", type=Path)
            if name == "import":
                sub.add_argument("--replace", action="store_true")
        if name == "launch":
            sub.add_argument("--grant", action="append", default=[], choices=sorted(pkg.PERMISSIONS))


def run(args, *, expected_current=None, pin=None, profile=None):
    from family import Family
    home = directory(args.home)
    op = args.command
    if op in ("install", "update") and pin is None and Family(home).read() is not None:
        raise ValueError("Szülői jóváhagyáshoz használd a Család felületet.")
    if op == "list":
        for path in sorted(home.glob("app-*")):
            if re.fullmatch("app-[a-z0-9_-]{1,30}", path.name) and not path.is_symlink():
                folder = directory(path)
                if (folder / "installed").exists():
                    _, m, checksum, _, _ = installed(folder, path.name[4:])
                    print(json.dumps({"id": m["id"], "version": m["version"], "title": m["title"],
                                      "permissions": m["permissions"], "sha256": checksum}))
        return 0
    if op in ("install", "update"):
        raw = pkg.read_file(args.package, MAX_PACKAGE)
        m, checksum, _, _ = pkg.snapshot(raw, args.expect_sha256)
        app_id = m["id"]
        pkg.require(op == "install" or args.id == app_id, "update id mismatch")
    else:
        app_id = args.id
    pkg.require(re.fullmatch("[a-z0-9_-]{1,30}", app_id), "invalid app id")
    path = home / ("app-" + app_id)
    if op == "status" and not path.exists():
        print("absent")
        return 0
    pkg.require(op == "install" or path.exists(), "not installed")
    folder = directory(path)
    if op in ACTIONS or op == "status":
        print(control(folder, op))
        return 0
    with lock(folder / "app.lock") as idle:
        pkg.require(idle, "application is busy")
        with Family(home).access(op, pin, profile) as family:
            (folder / "state").unlink(missing_ok=True)
            target = folder / "installed"
            pkg.require(target.exists() == (op != "install"), "already installed or missing application")
            # Revalidate the exact release reviewed by the user under the same lock
            # as the operation, including the installation-specific save identity.
            reviewed = None
            if expected_current is not None:
                reviewed = installed(folder, app_id)
                pkg.require((reviewed[0], reviewed[2]) == expected_current, "installation changed, refresh library")
            if op in ("import", "export"):
                from interchange import transfer
                scope, manifest, _, _, _ = installed(folder, app_id)
                return transfer(args, folder, family.saves(scope) if family else scope, manifest, directory(folder / "saves"))
            if op == "launch":
                return launch(folder, app_id, args.grant, reviewed, family)
            if op == "remove":
                target.unlink()
                print("removed", app_id)
                return 0
            if op == "update":
                scope, previous, _, _, _ = reviewed or installed(folder, app_id)
                pkg.require(version(m) > version(previous), "update requires a newer version")
            else:
                scope = secrets.token_hex(15)
            atomic(target, scope.encode("ascii") + bytes.fromhex(checksum) + raw)
            print(op, app_id, m["version"], checksum)
            return 0
