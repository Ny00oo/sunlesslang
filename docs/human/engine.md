# M5.0 · Két test és két óra

A motor első grafika nélküli példája három Sunless-modulból áll. A [Motion](../../examples/engine/src/Motion.sun) tartalmazza a pozíciót és sebességet. A [World](../../examples/engine/src/World.sun) két testet és két órát tart együtt. Az [App](../../examples/engine/src/App.sun) az indításért és a próbákért felel. A program nem kér fájlolvasási vagy konzolírási jogosultságot.

## Kipróbálás

A kicsomagolt Sunless könyvtárban futtasd a következő parancsokat. A make Linux x86-64 gépen C17 fordítót és OpenSSL fejlesztői csomagot igényel. A regressziós futtatóhoz Python 3.11 vagy újabb és jsonschema szükséges.

~~~sh
make
./sunless run examples/engine/src/App.sun Tick false 0.5 4
./sunless run examples/engine/src/App.sun Tick true 0.5 4
./sunless run examples/engine/src/App.sun Resume
./sunless run examples/engine/src/App.sun Batch 1000 false
python3 tools/regress.py examples/engine/suite.json examples/engine/src/App.sun --report-version 3
~~~

A Tick paraméterei a szünetjelző, a másodpercben mért képkockaidő és az első test vízszintes sebessége. A Tick minden hívásnál a kezdőállapotból indul. A Resume előbb fél másodperces szünetet tart, majd ugyanazon a világon negyed másodpercet halad.

| Próba | Első test x | Második test x | Szimuláció ideje | Felületi idő |
| --- | ---: | ---: | ---: | ---: |
| Indulás | 10 | 20 | 0 | 2 |
| Fél másodperc mozgás | 12 | 19 | 0,5 | 2,5 |
| Fél másodperc szünet az indulástól | 10 | 20 | 0 | 2,5 |
| Folytatás a szünet után | 11 | 19,5 | 0,25 | 2,75 |

## Állapot átadása

Az Advance a szünet és az időlépés után a két test x, y, vx, vy értékeit várja, végül a szimulációs és a felületi időt. A következő példa a szünet utáni állapotot adja át.

~~~sh
./sunless run examples/engine/src/App.sun Advance false 0.25 10 0 4 2 20 1 -2 0 0 2.5
~~~

Sunless-kódból közvetlenül a World.Step eljárás használható egy szerkeszthető World.State rekorddal. A bemenet és az előkészített következő állapot ellenőrzése között a régi világ érintetlen marad. Negatív vagy nem véges időlépés és nem véges eredmény esetén a Step hamis értéket ad. Az App felületén az accepted mező jelzi a sikert. A rollback esetben csak a második test mozgása csordul túl. Az első test és mindkét óra értéke is az eredeti marad.

A koordináták és az órák F32 számok. Az elmozduláshoz használt sebesség tengelyenként −8 és +8 közé korlátozott. A tárolt sebesség változatlan. A határ a G1-04 próbához választott helyi szabály. A modell nem kezel ütközést, dinamikus foglalást, törlést vagy párhuzamos rendszerütemezést.

## Lefedettség

A G1-01 és G1-02 mozgási és időzítési elvárásait a Tick és Resume, a G1-04 sebességkorlátját a fast és reverse eset ellenőrzi. A G1-03 órafrissítési szabályát a [Batch próba](engine-results.md) vizsgálja 0, 1 és 1000 sorban előállított testen. A Batch legfeljebb 1000 elemet fogad, határon kívül None értékkel tér vissza. A teljes G1-hez még külön entitástároló és rendszerütemező szükséges.

A 0.5.0 a fejlesztői csomag verziója. A Sunless.project fájlban az edition 0.4 a változatlan nyelvi kiadást jelöli.
