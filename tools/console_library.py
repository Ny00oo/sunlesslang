"""Full-screen offline game manager for the existing Sunless Windows host."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import time
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk

# The native launcher uses isolated Python, without site packages or cwd imports.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import library as lib
import family
import math_mage

INK, PANEL, TEXT, MINT = "#09111c", "#111f2e", "#e9f4fb", "#43ebcb"
PERMISSIONS = {"console.write": "kép, hang, bevitel és konzolkimenet",
               "fs.read": "csomagfájlok és saját mentések olvasása",
               "fs.write": "saját mentések írása"}


def describe(game):
    rights = "\n".join(f"• {p} — {PERMISSIONS[p]}" for p in game.permissions)
    return (f"{game.title}   /   {game.version}\n{game.identity}   ·   {game.author}\n\n"
            + (rights or "Nincs kért jogosultság."))


class Manager:
    def __init__(self, root, home):
        self.root = root
        self.store = lib.Library(home)
        self.pool = ThreadPoolExecutor(max_workers=2)
        self.busy = self.running = self.controlling = False
        self.games = []
        self.policy = None
        self.profile = None
        self.badge = tk.StringVar()
        self.header = tk.Label(root, textvariable=self.badge, fg=MINT, bg=INK, font=("Segoe UI", 13, "bold"),
                 anchor="e")
        self.header.grid(row=0, column=1, sticky="e", padx=22)
        root.title("Sunless  /  Telepített játékok")
        root.configure(bg=INK)
        root.geometry("960x620")
        root.attributes("-fullscreen", True)
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.bind("<Escape>", lambda e: self.close())
        root.bind("<F11>", lambda e: root.attributes("-fullscreen", not root.attributes("-fullscreen")))
        root.columnconfigure(0, weight=1, uniform="col")
        root.columnconfigure(1, weight=2, uniform="col")
        root.rowconfigure(2, weight=1)
        self.font = ("Segoe UI", 13)
        self.note = tk.StringVar()
        self.details = tk.StringVar()
        tk.Label(root, text="SUNLESS   /   Telepített játékok", bg=INK, fg=MINT,
                 font=("Segoe UI", 21, "bold")).grid(row=0, columnspan=2, sticky="w", padx=22, pady=14)
        self.buttons = []
        self.operations = {}
        def bar(row, entries):
            frame = tk.Frame(root, bg=INK)
            frame.grid(row=row, columnspan=2, sticky="ew", padx=16, pady=4)
            for i, (text, command) in enumerate(entries):
                frame.columnconfigure(i, weight=1, uniform="btn")
                b = tk.Button(frame, text=text, command=command, font=self.font, bg=PANEL, fg=TEXT,
                              activebackground=MINT, activeforeground=INK, bd=0, pady=9,
                              highlightcolor=MINT, highlightbackground=INK, highlightthickness=2)
                b.grid(row=0, column=i, sticky="ew", padx=3)
                self.buttons.append(b)
                self.operations[text] = b
        bar(1, [("Telepítés…", self.install), ("Frissítés…", lambda: self.install(True)),
                ("Lista újraolvasása", self.refresh), ("Család", self.settings), ("Vissza   Esc", self.close)])
        self.list = tk.Listbox(root, font=("Segoe UI", 14), bg=PANEL, fg=TEXT, height=4, width=12,
                               selectbackground=MINT, selectforeground=INK, exportselection=False,
                               highlightthickness=0, bd=0, activestyle="none")
        self.list.grid(row=2, column=0, padx=(20, 6), pady=8, sticky="nsew")
        self.list.bind("<<ListboxSelect>>", lambda e: self.show())
        self.list.bind("<Return>", lambda e: self.launch())
        self.list.bind("<Double-Button-1>", lambda e: self.launch())
        card = tk.Frame(root, bg=PANEL)
        card.grid(row=2, column=1, sticky="nsew", padx=(6, 20), pady=8)
        card.columnconfigure(0, weight=1)
        card.rowconfigure(0, weight=1)
        card.rowconfigure(2, minsize=155)
        self.art = tk.Canvas(card, highlightthickness=0, bg="#202b52", width=1, height=1)
        self.art.grid(row=0, column=0, sticky="nsew")
        self.art.bind("<Configure>", lambda e: self.cover())
        self.title = tk.Label(card, font=("Segoe UI", 22, "bold"), anchor="w", bg=PANEL, fg=MINT, width=1)
        self.title.grid(row=1, column=0, sticky="ew", padx=20, pady=(8, 0))
        info = tk.Label(card, textvariable=self.details, font=self.font, bg=PANEL, fg=TEXT,
                        justify="left", anchor="nw", padx=18, pady=14, width=1, height=1)
        info.grid(row=2, column=0, sticky="nsew")
        info.bind("<Configure>", lambda e: info.configure(wraplength=max(100, e.width-40)))
        bar(3, [("Indítás   Enter", self.launch), ("Szünet", lambda: self.control("suspend")),
                ("Folytatás", lambda: self.control("resume")), ("Leállítás", lambda: self.control("stop")),
                ("Eltávolítás…", self.remove)])
        self.operations["Indítás   Enter"].configure(bg=MINT, fg=INK)
        saves = tk.Frame(root, bg=INK)
        saves.grid(row=4, columnspan=2, padx=20, pady=8, sticky="w")
        self.slot = ttk.Combobox(saves, values=lib.SLOTS, state="readonly", width=9, font=self.font)
        self.slot.current(0)
        self.slot.pack(side="left")
        for text, restore in [("Biztonsági mentés…", False), ("Visszaállítás…", True)]:
            b = tk.Button(saves, text=text, font=self.font, bg=PANEL, fg=MINT, bd=0, padx=12,
                          pady=7, command=lambda r=restore: self.save(r))
            b.pack(side="left", padx=6)
            self.buttons.append(b)
            self.operations[text] = b
        tk.Label(root, textvariable=self.note, fg=MINT, bg=INK, font=self.font, anchor="w",
                 width=1).grid(row=5, columnspan=2, padx=20, pady=12, sticky="ew")
        self.header.lift()
        self.refresh()
        self.pad = None
        self.held = [None] * 4
        if sys.platform == "win32":
            import ctypes
            for dll in ("xinput1_4", "xinput9_1_0"):
                try:
                    self.pad = ctypes.WinDLL(dll, winmode=0x800).XInputGetState
                    break
                except (OSError, AttributeError):
                    continue
            if self.pad:
                root.after(100, self.controller)

    def controller(self):
        import ctypes
        self.root.after(90, self.controller)
        # Native confirmation and file dialogs require their own explicit input.
        if not self.root.focus_displayof() or self.root.grab_current():
            self.held = [None] * 4
            return
        pressed = 0
        for index in range(4):
            packet = ctypes.create_string_buffer(16)
            if self.pad(index, packet):
                self.held[index] = None
                continue
            down = int.from_bytes(packet.raw[4:6], "little")
            if self.held[index] is not None:
                pressed |= down & ~self.held[index]
            self.held[index] = down
        if not pressed:
            return
        if pressed & 0x2000:
            self.close()
        elif pressed & 3 and self.games and not self.busy:
            i = self.list.curselection()
            index = ((i[0] if i else 0) + (-1 if pressed & 1 else 1)) % len(self.games)
            self.list.selection_clear(0, "end")
            self.list.selection_set(index)
            self.list.activate(index)
            self.list.see(index)
            self.list.focus_set()
            self.show()
        elif pressed & 12:
            widget = self.root.focus_get()
            if widget:
                (widget.tk_focusPrev() if pressed & 4 else widget.tk_focusNext()).focus_set()
        elif pressed & 0x1000:
            widget = self.root.focus_get()
            if widget in self.buttons:
                widget.invoke()
            elif widget == self.slot:
                self.slot.current((self.slot.current()+1) % len(lib.SLOTS))
            elif widget == self.list:
                self.launch()

    def close(self):
        if self.busy or self.controlling:
            self.note.set("Előbb állítsd le a játékot, vagy várd meg a művelet végét.")
            return
        self.pool.shutdown(wait=False)
        self.root.destroy()

    def actions(self):
        game = self.selected()
        idle = not self.busy and not self.controlling
        for name, button in self.operations.items():
            if name in ("Szünet", "Folytatás", "Leállítás"):
                enabled = self.running and not self.controlling
            elif name in ("Telepítés…", "Lista újraolvasása", "Vissza   Esc", "Család"):
                enabled = idle
            else:
                enabled = idle and game is not None
                if name == "Biztonsági mentés…":
                    enabled = enabled and "fs.write" in game.permissions
                if name == "Visszaállítás…":
                    enabled = enabled and "fs.read" in game.permissions
            button.configure(state="normal" if enabled else "disabled", disabledforeground="#71879b")
        ready = idle and game and self.allowed(game)
        self.operations["Indítás   Enter"].configure(bg=MINT if ready else PANEL,
                                                     state="normal" if ready else "disabled")
        self.slot.configure(state="readonly" if idle and game else "disabled")

    def work(self, job, done, game=False, control=False):
        if control:
            if not self.running or self.controlling:
                return
            self.controlling = True
        else:
            if self.busy or self.controlling:
                return
            self.busy = True
            self.running = game
            if game:
                self.started = time.monotonic()
            self.note.set("Játék fut…" if game else "Ellenőrzés folyamatban…")
            self.list.configure(state="disabled")
        self.actions()
        future = self.pool.submit(job)

        def poll():
            # Finish the stop acknowledgement first so refresh cannot be
            # discarded by the guard against concurrent library operations.
            if not future.done() or (game and self.controlling):
                if game and self.policy:
                    self.update_badge()
                self.root.after(60, poll)
                return
            if control:
                self.controlling = False
            else:
                self.busy = self.running = False
                self.list.configure(state="normal")
            self.actions()
            try:
                result = future.result()
            except Exception as exc:
                self.note.set("A művelet sikertelen.")
                messagebox.showerror("Sunless", str(exc)[:600], parent=self.root)
                return
            done(result)
        self.root.after(60, poll)

    def selected(self):
        sel = self.list.curselection()
        return self.games[sel[0]] if sel else None

    def cover(self):
        # Render the same dusk motif as the native launcher, without guest assets.
        c = self.art
        w, h = c.winfo_width(), c.winfo_height()
        c.delete("all")
        if h < 30:
            return
        game = self.selected()
        import random
        rng = random.Random(game.identity if game else "sunless")
        for i in range(80):
            x, y = rng.randrange(w), rng.randrange(h)
            c.create_oval(x, y, x+2, y+2, fill="#94aec8", outline="")
        radius = min(w*.14, h*.30)
        x, y = w*.74, h*.46
        c.create_oval(x-radius, y-radius, x+radius, y+radius, fill="#ffb070", outline="")
        for i in range(7):
            line = y + i*radius/7
            c.create_rectangle(x-radius, line, x+radius, line+1+i*.7, fill="#202b52", outline="")
        for base, color in ((.54, "#3a486e"), (.72, "#233659"), (.87, PANEL)):
            ridge = [(0, h)]
            for i in range(17):
                ridge.append((w*i/16, h*(base + rng.uniform(-.13, .13))))
            c.create_polygon(ridge+[(w, h)], fill=color, outline="")

    def allowed(self, game):
        if not self.policy:
            return True
        child = self.policy["profiles"][self.profile]
        return (child["allow"].get(game.identity) == family.release(*game.reviewed)
                and child["day"] <= family.today() and family.remaining(child) > 0)

    def update_badge(self):
        if not self.policy:
            self.badge.set("")
            return
        child = self.policy["profiles"][self.profile]
        if child["day"] > family.today():
            self.badge.set("Ellenőrizd a rendszerórát")
            return
        left = family.remaining(child)
        if self.running:
            left = max(0, left - int(time.monotonic() - self.started))
        self.badge.set(f'{child["name"][:16]}   ·   {left//60}:{left%60:02d} perc maradt')

    def pin(self, title="Szülői PIN"):
        return simpledialog.askstring("Család", title, parent=self.root, show="*")

    def new_pin(self):
        first = self.pin("Új szülői PIN (6–12 számjegy)")
        if first is None:
            return None
        if first != self.pin("Ismételd meg a PIN-t"):
            self.note.set("A két PIN nem egyezik.")
            return None
        return first

    def settings(self):
        if self.busy or self.controlling:
            return
        store = self.store.family
        def name():
            return simpledialog.askstring("Család", "Gyermek neve vagy beceneve", parent=self.root)
        def minutes(initial=60):
            return simpledialog.askinteger("Család", "Napi keret percben (0 = tiltás)",
                                           parent=self.root, initialvalue=initial, minvalue=0, maxvalue=1440)
        if not self.policy:
            if store.inactive():
                pin = self.pin("Családi mód visszakapcsolása – szülői PIN")
                if pin is not None:
                    self.work(lambda: store.toggle(pin, enable=True), lambda _: self.refresh())
                return
            if not self.ask("Családi mód", "A közvetlen .sun indítás letiltódik a játéktárban. "
                            "A profilok új mentési tárat kapnak. Minden játékverzióhoz jóváhagyás kell. "
                            "Nincs online PIN-helyreállítás. Bekapcsolod?"):
                return
            child = name()
            limit = minutes() if child else None
            pin = self.new_pin() if limit is not None else None
            if pin is not None:
                self.work(lambda: store.setup(pin, child, limit), lambda _: self.refresh())
            return
        game = self.selected()
        kids = self.policy["profiles"]
        keys = list(kids)
        dialog = tk.Toplevel(self.root)
        dialog.title("Családi beállítások")
        dialog.transient(self.root)
        dialog.configure(bg=PANEL)
        dialog.resizable(False, False)
        tk.Label(dialog, text="Gyermekprofilok", font=("Segoe UI", 18, "bold"),
                 bg=PANEL, fg=MINT).pack(pady=12)
        picker = ttk.Combobox(dialog, state="readonly", width=48, font=self.font, values=[
            f'{kids[key]["name"]}   /   {kids[key]["limit"]} perc naponta' for key in keys])
        picker.current(keys.index(self.profile))
        picker.pack(padx=22, pady=8)
        tk.Label(dialog, text=game.title[:40] if game else "Nincs kiválasztott játék",
                 bg=PANEL, fg=TEXT, font=self.font).pack(pady=6)

        def choose(action):
            key = keys[picker.current()]
            child = kids[key]
            dialog.destroy()
            options = {}
            if action == "add":
                options["name"] = name()
                if not options["name"]:
                    return
            if action in ("add", "limit"):
                options["minutes"] = minutes(child["limit"] if action == "limit" else 60)
                if options["minutes"] is None:
                    return
            if action == "pin":
                options["new_pin"] = self.new_pin()
                if options["new_pin"] is None:
                    return
            if action == "review":
                pin = self.pin()
                if pin is not None:
                    def display(result):
                        self.note.set("Szülői áttekintés")
                        messagebox.showinfo("Math Mage · Eredmények", math_mage.summary(result), parent=self.root)
                    self.work(lambda: math_mage.report(self.store, game, key, pin), display)
                return
            if action == "disable":
                if self.ask("Kikapcsolás", "A játékok, a telepítés és a közvetlen .sun indítás "
                            "ismét szülői korlátozás nélkül elérhetők lesznek. Kikapcsolod a családi módot?"):
                    pin = self.pin()
                    if pin is not None:
                        self.work(lambda: store.toggle(pin, enable=False), lambda _: self.refresh())
                return
            if action == "delete" and not self.ask("Profil törlése", child["name"] +
                    "\nA mentések elérhetetlenné válnak. Törlöd a profilt?"):
                return
            if action in ("allow", "deny"):
                options["game"] = game
                if not self.ask("Engedélyezés" if action == "allow" else "Tiltás",
                                child["name"] + "\n\n" + describe(game) + "\n\nSHA-256\n" +
                                game.checksum + "\n\nMegerősíted?"):
                    return
            pin = self.pin("Jelenlegi szülői PIN")
            if pin is not None:
                self.work(lambda: store.change(pin, action, profile=key, **options),
                          lambda _: self.refresh())

        for action, text in [("switch", "Profil aktiválása"), ("add", "Új profil"),
                             ("limit", "Napi keret beállítása"), ("review", "Math Mage · Eredmények"),
                             ("allow", "Játék engedélyezése"),
                             ("deny", "Játék tiltása"), ("pin", "Szülői PIN cseréje"),
                             ("delete", "Profil törlése"), ("disable", "Családi mód kikapcsolása")]:
            if action == "review" and (not game or game.identity != "math-mage"):
                continue
            enabled = (game or action not in ("allow", "deny")) and (action != "delete" or len(kids)>1)
            tk.Button(dialog, text=text, command=lambda a=action: choose(a), bg=INK, fg=TEXT,
                      state="normal" if enabled else "disabled", font=self.font, bd=0, pady=5
                      ).pack(fill="x", padx=22, pady=3)
        tk.Button(dialog, text="Vissza", command=dialog.destroy, font=self.font, bg=MINT, bd=0
                  ).pack(fill="x", padx=22, pady=12)
        dialog.bind("<Escape>", lambda e: dialog.destroy())
        dialog.update_idletasks()
        dialog.geometry(f"+{max(0,(dialog.winfo_screenwidth()-dialog.winfo_width())//2)}+"
                        f"{max(0,(dialog.winfo_screenheight()-dialog.winfo_height())//2)}")
        dialog.grab_set()
        picker.focus_set()

    def authorize(self, task):
        if self.policy:
            pin = self.pin()
            if pin is None:
                return
        else:
            pin = None
        task(pin)

    def show(self):
        self.actions()
        game = self.selected()
        self.update_badge()
        self.cover()
        self.title.configure(text=game.title if game else "Helyi játéktár")
        if game:
            detail = describe(game).split("\n", 1)[1]
            if not self.allowed(game):
                detail = "Zárolva   /   Családi jóváhagyás vagy játékidő szükséges.\n" + detail
            self.details.set(f"v{game.version}   ·   {detail}")
        else:
            self.details.set("Válassz helyi .sunapp fájlt a Telepítés gombbal.\n"
                             "A mellékelt játék a packages/Lamps.sunapp fájlban található.")

    def refresh(self, identity=None):
        old = self.selected()
        keep = identity or (old.identity if old else None)
        def loaded(result):
            self.list.delete(0, "end")
            (self.games, broken), self.policy = result
            self.profile = self.policy["active"] if self.policy else None
            index = 0
            for i, game in enumerate(self.games):
                self.list.insert("end", "  " + game.title)
                if game.identity == keep:
                    index = i
            if self.games:
                self.list.selection_set(index)
                self.list.activate(index)
                self.list.see(index)
            self.list.focus_set()
            self.show()
            self.note.set(f"{len(self.games)} játék   /   F11 nézetváltás" +
                          ("   /   Hibás telepítés: " + ", ".join(broken) if broken else ""))
        self.work(lambda: (self.store.scan(), self.store.family.read()), loaded)

    def ask(self, title, text):
        return messagebox.askyesno(title, text, parent=self.root, default="no")

    def install(self, update=False):
        old = self.selected() if update else None
        if self.busy or (update and not old):
            return
        path = filedialog.askopenfilename(parent=self.root, filetypes=[("Sunless", "*.sunapp")])
        if not path:
            return

        def review(candidate):
            self.note.set("A csomag ellenőrzése sikerült.")
            if old and old.identity != candidate.identity:
                self.note.set("Másik játék csomagját választottad.")
                return
            title = "Frissítés" if old else "Telepítés"
            before = f"Jelenlegi verzió: {old.version}\n" if old else ""
            if old:
                extra = sorted(set(candidate.permissions) - set(old.permissions))
                if extra:
                    before += "Új jogosultságok: " + ", ".join(extra) + "\n"
            if self.ask(title, before + describe(candidate) + "\n\nSHA-256\n" + candidate.checksum +
                        "\n\nCsak megbízható forrást válassz. Folytatod?"):
                self.authorize(lambda pin: self.work(lambda: self.store.install(path, candidate, old, pin=pin),
                                                     lambda _: self.refresh(candidate.identity)))
        self.work(lambda: lib.inspect(path), review)

    def launch(self):
        game = self.selected()
        if not self.busy and game and self.allowed(game) and self.ask("Egyszeri engedély", describe(game) +
                                               "\n\nEngedélyezed és elindítod?"):
            self.current = game
            def finished(code):
                if self.policy:
                    self.refresh()
                else:
                    self.note.set("Játék vége." if not code else f"Kilépési kód: {code}")
            self.work(lambda: self.store.manage("launch", game, game.permissions, profile=self.profile),
                      finished, game=True)

    def control(self, action):
        if self.running:
            self.work(lambda: lib.life.control(self.store.folder(self.current.identity), action),
                      lambda state: self.note.set({"running": "Játék fut", "suspended": "Szünet",
                                                   "stopped": "Leállítva"}.get(state, state)), control=True)

    def remove(self):
        game = self.selected()
        if not self.busy and game and self.ask("Eltávolítás", describe(game) +
                "\n\nÚjratelepítéskor új mentési tár indul. A régi mentéseket előbb exportáld!"
                "\n\nEltávolítod a játékot?"):
            self.authorize(lambda pin: self.work(lambda: self.store.manage("remove", game, pin=pin),
                                                 lambda _: self.refresh()))

    def save(self, restore):
        game, slot = self.selected(), self.slot.get()
        if self.busy or not game:
            return
        dialog = filedialog.askopenfilename if restore else filedialog.asksaveasfilename
        path = dialog(parent=self.root, defaultextension=".sunsave",
                      filetypes=[("Sunless", "*.sunsave")])
        if not path:
            return
        if restore and not self.ask("Visszaállítás", f"{game.identity}   /   {slot}\n"
                                    "A meglévő mentés felülíródik. Folytatod?"):
            return
        self.authorize(lambda pin: self.work(
            lambda: self.store.save(game, slot, path, restore=restore, replace=restore,
                                    pin=pin, profile=self.profile),
            lambda n: self.note.set(f"{slot}   /   Sikeres átvitel   ·   {n} bájt")))


if __name__ == "__main__":
    root = tk.Tk()
    Manager(root, Path.home() / ".sunless" / "apps")
    root.mainloop()
