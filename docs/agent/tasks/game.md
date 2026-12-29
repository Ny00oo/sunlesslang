# Játéksablon · Fénylánc

Másold a `examples/templates/game/Lamps.sun` és a `examples/templates/game/app.json` fájlt közös új mappába. A játékban a bal és jobb nyíl választ lámpát, a szóköz átbillenti a kijelölt lámpát és közvetlen szomszédait. Az R újrakezd, az Esc kilép. A cél mind az öt lámpa felkapcsolása.

A Move eljárás végzi a szabályt, a Play kezeli a `std.console.input.Pressed` eseményeket és rajzol. Először a szabályt módosítsd. Az eredeti változatban a 0 állapotból a 0. majd a 3. pozíció 31-et ad. A `docs/roadmap/M15.2.md` mutatja a fordítást és a teszteket.
