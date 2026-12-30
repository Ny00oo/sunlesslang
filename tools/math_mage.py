"""Read a selected child's Math Mage book without switching profiles or running game code."""
import subprocess
import tempfile

import family
import lifecycle as life
import sunapp as pkg

SCHOOLS = ("Összeadás · Tűz", "Kivonás · Jég", "Szorzás · Villám", "Osztás · Természet")
LEVELS = ("Kezdő", "Haladó", "Mester")
CLOCKS = ("Kikapcsolva", "Stopper", "30 másodperces cél")


def decode_book(data):
    pkg.require(len(data) == 29 and data[:3] == b"MM\x01" and 1 <= data[3] <= 3 and data[4] <= 2,
                "Sérült vagy ismeretlen Math Mage mentés.")
    counts = [int.from_bytes(data[i:i+3], "little") for i in range(5, 29, 3)]
    return data[3], data[4], list(zip(counts[:4], counts[4:]))


def report(store, game, profile, pin):
    pkg.require(game.identity == "math-mage", "Válaszd a Math Mage játékot.")
    folder = store.folder(game.identity)
    with life.lock(folder / "app.lock") as idle:
        pkg.require(idle, "Előbb zárd be a játékot.")
        with store.family.locked() as policy:
            pkg.require(policy and profile in policy["profiles"], "Ismeretlen profil.")
            store.family.verify(policy, pin)
            scope, manifest, checksum, _, _ = life.installed(folder, game.identity)
            pkg.require((scope, checksum) == game.reviewed and "fs.write" in manifest["permissions"],
                        "A telepítés megváltozott.")
            name = policy["profiles"][profile]["name"]
            if not (folder / "saves").exists():
                return name, None
            saves = life.directory(folder / "saves", create=False)
            with tempfile.TemporaryDirectory(dir=folder) as work:
                proc = subprocess.run([pkg.VM, "--save-root", saves, "--save-app",
                                       family.save_scope(profile, scope), "slot-get", "save:0"],
                                      capture_output=True, timeout=30, cwd=work)
            if proc.returncode == 2 and proc.stderr.strip() == b"Slot transfer failed (2)":
                return name, None
            pkg.require(proc.returncode == 0, "A mentés nem olvasható.")
            return name, decode_book(proc.stdout)


def summary(result):
    name, book = result
    if book is None:
        return name + "\nMég nincs mentett gyakorlás."
    level, clock, rows = book
    wins = sum(w for w, _ in rows)
    attempts = sum(w + m for w, m in rows)
    lines = [name + "   /   " + LEVELS[level-1], "Időmérés  ·  " + CLOCKS[clock],
             f"\nMegoldott feladatok  ·  {wins}\nVálaszok összesen  ·  {attempts}\n"]
    for school, (correct, missed) in zip(SCHOOLS, rows):
        total = correct + missed
        score = f"{correct}/{total} helyes ({100*correct/total:.0f}%)" if total else "még nincs válasz"
        lines.append(f"{school}    {score}")
    lines.append("\nMinden beküldött válasz számít, az újrapróbálkozás is.")
    return "\n".join(lines)
