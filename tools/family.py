"""Local, opt-in family policy for the Sunless application store."""
from contextlib import contextmanager
import datetime
import hashlib
import hmac
import re
import secrets
import time
import math

import lifecycle as life
import sunapp as pkg

MAX = 1024 * 1024
require = pkg.require


def today():
    return datetime.date.today().toordinal()


def check_name(name):
    require(isinstance(name, str) and name.isprintable() and 0 < len(name) <= 32
            and name.strip() == name, "Érvénytelen profilnév.")


def number(n, maximum):
    return type(n) is int and 0 <= n <= maximum


def hexstr(value, length):
    return isinstance(value, str) and re.fullmatch("[0-9a-f]{%d}" % length, value)


def validate(d):
    bad = "Sérült családi beállítások."
    require(type(d) is dict and type(d.get("schema")) is int and d["schema"] == 1 and hexstr(d.get("salt"), 32)
            and hexstr(d.get("hash"), 64) and number(d.get("attempts"), 4)
            and number(d.get("blocked"), 2**53), bad)
    kids = d.get("profiles")
    require(type(kids) is dict and 1 <= len(kids) <= 16 and
            hexstr(d.get("active"), 30) and d["active"] in kids, bad)
    for key, p in kids.items():
        require(hexstr(key, 30) and type(p) is dict and number(p.get("limit"), 1440)
                and number(p.get("used"), 86400) and number(p.get("day"), 3652059) and p["day"] > 0
                and type(p.get("allow")) is dict, bad)
        check_name(p.get("name"))
        for game, digest in p["allow"].items():
            require(re.fullmatch("[a-z0-9_-]{1,30}", game) and hexstr(digest, 64), bad)
    return d


def derive(pin, salt):
    require(isinstance(pin, str) and re.fullmatch("[0-9]{6,12}", pin),
            "A PIN 6–12 számjegy legyen.")
    return hashlib.pbkdf2_hmac("sha256", pin.encode("ascii"), bytes.fromhex(salt), 600000).hex()


def set_pin(d, pin):
    salt = secrets.token_hex(16)
    d.update(salt=salt, hash=derive(pin, salt), attempts=0, blocked=0)


def add(d, name, minutes):
    check_name(name)
    require(not any(p["name"].casefold() == name.casefold() for p in d["profiles"].values()),
            "Már van ilyen nevű profil.")
    require(len(d["profiles"]) < 16 and number(minutes, 1440), "Érvénytelen profil vagy napi keret.")
    key = secrets.token_hex(15)
    d["profiles"][key] = dict(name=name, limit=minutes, used=0, day=today(), allow={})
    d["active"] = key


def release(scope, checksum):
    return pkg.digest(bytes.fromhex(scope + checksum))


def remaining(p):
    require(today() >= p["day"], "A dátum visszalépett. Ellenőrizd a rendszerórát.")
    return max(0, p["limit"] * 60 - (p["used"] if today() == p["day"] else 0))


class Family:
    def __init__(self, home, *, inactive=False):
        self.home = life.directory(home)
        self.folder = self.home / ("family-off" if inactive else "family")
        self.path = self.folder / "policy.json"

    def read(self):
        try:
            self.folder.lstat()
        except FileNotFoundError:
            return None
        life.directory(self.folder, create=False)
        return validate(life.read_metadata(self.path, MAX))

    def write(self, d):
        raw = pkg.encode(validate(d))
        require(len(raw) <= MAX, "Túl nagy beállításfájl.")
        life.atomic(self.path, raw)

    @contextmanager
    def locked(self):
        with life.lock(self.home / "family.lock") as idle:
            require(idle, "Másik családi művelet vagy játék fut.")
            yield self.read()

    def inactive(self):
        return Family(self.home, inactive=True).read() is not None

    def idle(self):
        for path in self.home.glob("app-*"):
            with life.lock(life.directory(path) / "app.lock", create=False) as idle:
                require(idle, "Előbb zárd be a futó játékokat.")

    def toggle(self, pin, *, enable):
        # One rename switches both launchers. Preserve profile IDs, time and saves.
        archived = Family(self.home, inactive=True)
        source, target = (archived, self) if enable else (self, archived)
        with source.locked() as d:
            require(d is not None and target.read() is None, "A családi mód állapota megváltozott.")
            source.verify(d, pin)
            self.idle()
            source.folder.rename(target.folder)

    def setup(self, pin, name, minutes):
        with self.locked() as existing:
            require(existing is None and not self.inactive(), "A családi mód már aktív.")
            d = dict(schema=1, profiles={})
            add(d, name, minutes)
            set_pin(d, pin)
            self.idle()
            self.folder.mkdir(mode=0o700)
            self.write(d)

    def verify(self, d, pin):
        require(pin is not None, "Szülői PIN szükséges.")
        now = int(time.time())
        require(now >= d["blocked"], "Várj a következő PIN-próbálkozással.")
        if not hmac.compare_digest(derive(pin, d["salt"]), d["hash"]):
            d["attempts"] += 1
            if d["attempts"] >= 5:
                d.update(attempts=0, blocked=now+60)
            self.write(d)
            raise ValueError("Hibás szülői PIN.")
        if d["attempts"] or d["blocked"]:
            d.update(attempts=0, blocked=0)
            self.write(d)

    def change(self, pin, action, *, profile, name=None, minutes=None, game=None, new_pin=None):
        with self.locked() as d:
            require(d is not None, "Nincs aktív családi mód.")
            self.verify(d, pin)
            kids = d["profiles"]
            require(profile in kids, "Ismeretlen profil.")
            p = kids[profile]
            if action == "add":
                add(d, name, minutes)
            elif action == "switch":
                d["active"] = profile
            elif action == "delete":
                require(len(kids) > 1, "Az utolsó profil nem törölhető.")
                del kids[profile]
                if profile == d["active"]:
                    d["active"] = next(iter(kids))
            elif action == "limit":
                require(number(minutes, 1440), "A keret 0–1440 perc lehet.")
                p["limit"] = minutes
            elif action == "pin":
                set_pin(d, new_pin)
            elif action in ("allow", "deny"):
                require(game is not None and re.fullmatch("[a-z0-9_-]{1,30}", game.identity), "Válassz játékot.")
                if action == "allow":
                    scope, _, checksum, _, _ = life.installed(
                        life.directory(self.home / ("app-" + game.identity)), game.identity)
                    require((scope, checksum) == game.reviewed, "A telepítés megváltozott.")
                    p["allow"][game.identity] = release(scope, checksum)
                else:
                    p["allow"].pop(game.identity, None)
            else:
                raise ValueError("Ismeretlen művelet.")
            self.write(d)

    @contextmanager
    def access(self, action, pin=None, profile=None):
        # App lock is already held; setup refuses any active app lock.
        if self.read() is None:
            # Serialize the transition to family mode with admission. The app
            # lock remains held after the short admission lock is released.
            with self.locked() as current:
                require(current is None and profile is None, "A családi beállítások megváltoztak.")
            yield None
            return
        with self.locked() as d:
            require(d and (profile is None or profile == d["active"]), "A profil megváltozott.")
            if action != "launch":
                self.verify(d, pin)
            yield Session(self, d)


def save_scope(profile, installation):
    return pkg.digest(bytes.fromhex(profile + installation))[:30]


class Session:
    def __init__(self, family, d):
        self.family, self.d = family, d
        self.key = d["active"]
        self.p = d["profiles"][self.key]

    def saves(self, scope):
        return save_scope(self.key, scope)

    @contextmanager
    def budget(self, identity, scope, checksum, timeout):
        p = self.p
        require(p["allow"].get(identity) == release(scope, checksum),
                "Ehhez a játékverzióhoz szülői jóváhagyás szükséges.")
        day = today()
        left = remaining(p)
        require(left > 0 and day == today(), "A napi játékidő elfogyott.")
        if day > p["day"]:
            p.update(day=day, used=0)
        midnight = datetime.date.fromordinal(day + 1)
        seconds = min(left, (timeout+999)//1000, int(time.mktime(midnight.timetuple()) - time.time()))
        require(seconds > 0, "A következő napon indítsd újra a játékot.")
        # Reserve before spawning. A killed supervisor cannot give back play time.
        p["used"] += seconds
        self.family.write(self.d)
        start = time.monotonic()
        try:
            yield min(timeout, seconds * 1000)
        finally:
            elapsed = max(1, math.ceil(time.monotonic() - start))
            p["used"] -= max(0, seconds - elapsed)
            self.family.write(self.d)
