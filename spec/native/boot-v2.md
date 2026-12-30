# SUNBOOT v2 – Grafikus átadás

A v2 a [v1](boot-v1.md) 64 bájtos, little-endian fejlécét és 24 bájtos
rekordjait használja. A verzió mező értéke 2. A teljes méret pontosan
64 + 24 × rekordszám + 32, legfeljebb 98 400 bájt. A 25 lapos foglalás
változatlan. A v1 olvasó továbbra is elutasítja a v2 adatot. A v1 marad
a videó nélküli indítás formátuma.

A 32 bájtos bővítmény közvetlenül az utolsó kitöltött rekord után kezdődik.
Az eltolások a bővítmény kezdetétől értendők.

| Eltolás | Bájt | Jelentés |
|---:|---:|---|
| 0 | 8 | Fizikai kezdőcím, 4096 bájtra igazítva |
| 8 | 8 | Az elérhető képmemória pontos hossza bájtban |
| 16 | 4 | Látható szélesség pixelben |
| 20 | 4 | Látható magasság sorokban |
| 24 | 4 | Két egymást követő sor kezdete közötti távolság pixelben |
| 28 | 4 | 0 = RGBX, 1 = BGRX, a memóriában növekvő cím szerint |

A méretek 1 és 4096 közöttiek. A sorhossz legalább a szélesség, legfeljebb
8192 pixel. A teljes képmemória legalább 4 × sorhossz × magasság,
legfeljebb 32 MiB. A negyedik bájt nulla. A látható szélesség és a
sorhossz közötti kitöltés érintetlen marad.

Pontosan egy 9-es típusú display rekord szükséges. Kezdete azonos a fizikai
kezdőcímmel, hossza a bájtméret lapméretre felfelé kerekítve. A végcím
nem lépheti túl a fizikai címszélességet és a v1 címkorlátját. A tartomány
nem fedhet másik rekordot. A betöltő a saját foglalása fölötti, különálló
eszközmemóriát fogadja el. A kernel a leíró és a rekord egyezését
a laptáblák létrehozása előtt ellenőrzi.

A C-ellenőrző a native/display.h és native/check.h fájlban található.
A fejlesztői gép ellenőrzője a tools/boot_contract.py validate_video
függvénye. A tests/m17_4_display.py a két verziót, a hosszakat és a hibás
képleírókat vizsgálja.
