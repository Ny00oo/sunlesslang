# Automatikus ellenőrzés és csomagolás

A `tools/pipeline.py` parancsot a kiadás gyökeréből hívd meg. Először kimenet nélkül ellenőrizz: `python tools/pipeline.py examples/templates/game/Lamps.sun`. A `examples/templates/game/tests.json` a változatlan eredményeket rögzíti. A programot javítsd, ha a várt viselkedés helyes.

A JSON-jelentésben nézd meg az ok, stage és tests mezőket. Hibánál a diagnostic.code és a forráshely alapján keresd az okot. A teszt nem kap grafikus vagy fájljogot. Különítsd el a logikát az ablakkezeléstől. A Main hatásait ne bővítsd automatikusan.

Új csomaghoz add meg a `--output uj.sunapp` kapcsolót. Ellenőrizd a published mezőt és a package_sha256 értéket. A telepítés és a jogosultságok jóváhagyása külön lépés. Lásd `docs/roadmap/M15.3.md`.
