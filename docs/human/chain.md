# M5.6 · Két felvétel, hat képkocka

## A második lépés hatása a hatodikra

A projekt gyökeréből futtatható két próba ugyanazt a hat eredeti bemenetet használja. Az első a második lépés szünetét változatlanul hagyja. A második a helyére fél másodpercnyi mozgást, gyorsítást és eltolást tesz.

~~~sh
make
./sunless run examples/engine/src/App.sun ChainFrames 2 0 1    1 0.5 0 1 1 0.5   1 0.5 0 1 2 0.5
./sunless run examples/engine/src/App.sun ChainFrames 2 2 0.5  1 0.5 0 1 1 0.5   1 0.5 0 1 2 0.5
~~~

A ChainFrames első három argumentuma a módosítandó képkocka sorszáma, az új üzemmód és az új időlépés. Utánuk hat eredeti [üzemmód és időlépés](replay.md) pár következik. A sorszám 1-től 6-ig érvényes. A [RollbackFrames](rollback.md) ezzel szemben a már megtett lépések számát várja.

| Képkocka | Eredeti x | Új x | Mi történik az új futásban? |
| ---: | ---: | ---: | --- |
| 1 | 13 | 13 | A korábbi eredmény megmarad. |
| 2 | 13 | 16 | A szünet helyére mozgás kerül. |
| 3 | 16,5 | 20 | Az első felvétel véget ér. |
| 4 | 20,5 | 24,5 | A második felvétel az új jelenetből indul. |
| 5 | 20,5 | 24,5 | Csak a felület órája halad. |
| 6 | 24,5 | 29 | Az új sebességgel folytatódik a mozgás. |

A módosított futásban firstDifference = 2, code = 0 és mismatch = 0. A left és right mező egyenként három tervet és teljes jelenetet tartalmaz. A negyedik képkocka például a right.first mezőben található.

## Használat a motorban

A [Replay modul](../../examples/engine/src/Replay.sun) Chain rekordja két Recording értéket őriz. A következő műveletek a bemutató üzemmódjain kívül tetszőleges Scheduler.Graph értékkel is használhatók.

1. Az Extend bemenete az első felvétel és három új parancs egy Tape rekordban. Az első felvétel végállapotából rögzíti a másodikat. A meglévő első felvételt itt még nem ellenőrzi.
2. Két meglévő felvételt a Chain rekord left és right mezőibe helyezhetsz. A CheckChain előbb összeveti a harmadik lépés utáni és a negyedik lépés előtti jelenetet. Az órákat, a szabad és foglalt helyek generációit, valamint az opcionális komponenseket is vizsgálja. Eltéréskor −1-et ad. Ha a jelenetek egyeznek, sorban ellenőrzi a két felvételt. Az eredmény 0 siker esetén, különben az első hibás képkocka sorszáma 1 és 6 között.
3. A Revise ellenőrzi az eredeti láncot, majd a kiválasztott lépés előtti állapotból folytatja a szimulációt. Csak egy bemenetet cserél. Ha az első három lépés egyike változik, az új harmadik állapotból a második felvételt is elkészíti az eredeti parancsokkal. A 4–6. lépés módosításakor az első felvétel érintetlen marad. Végül a teljes új láncot ellenőrzi.

## A Revision értelmezése

| code | Jelentés | mismatch |
| ---: | --- | --- |
| 0 | A módosított lánc ellenőrzése sikerült | 0 |
| −1 | Hibás képkockasorszám | 0 |
| −2 | Az eredeti két felvétel közös jelenete eltér | 0 |
| −3 | Az eredeti történet nem reprodukálható | 1–6 |
| −4 | A módosított történet ellenőrzése meghiúsult | −1 a határon, különben 1–6 |

Elutasításkor a chain mező az eredeti két felvételt tartalmazza. Elfogadáskor a firstDifference az első eltérő terv vagy jelenet sorszáma. Ha a kimenetek egyeznek, értéke 0. A képkockák saját plan.code értékeit is ellenőrizd. Például egy szabályosan visszautasított, túlcsorduló harmadik lépés után a negyedik képkocka a megőrzött állapotból folytatható.

## Költség és korlátok

A bemutató hat lépésben létrehozza az eredetit. A Revise két teljes ellenőrzése további 12 lépés. Ha az i. bemenet változik, maga a módosítás 7 − i lépést futtat. A tesztprogram a VM hívásszámait is ellenőrzi. Az ellenőrző futások ugyanazt a motort használják. A Python referencia külön számol, mind a hat lépést egyetlen ciklusban.

A prototípus pontosan két háromlépéses felvételt kezel memóriában. A Revise eredménye újabb módosítás bemenete lehet. A ChainFrames minden indításkor új bemutató jelenetet hoz létre.

[Próbák](chain-results.md) · [API](../agent/chain-api.json) · [Tesztek](../../tests/chain.py)
