# M5.1 · Entitások létrehozása és törlése

Az [Entity modul](../../examples/engine/src/Entity.sun) két test számára tart fenn helyet, és együtt kezeli őket a világ óráival. A tároló fix méretű. A korábbi Tick, Advance, Resume és Batch belépési pontok továbbra is az M5.0 példáit futtatják.

## Kipróbálás

A kicsomagolt Sunless könyvtárban futtasd a következő parancsokat.

~~~sh
make
./sunless run examples/engine/src/App.sun Lifecycle false 0.5
./sunless run examples/engine/src/App.sun Recycle 1000
python3 tools/regress.py examples/engine/entities.json examples/engine/src/App.sun --report-version 3
~~~

A Lifecycle két entitást hoz létre, megpróbálja túllépni a kapacitást, majd törli az elsőt. A helyére új test kerül. A régi azonosítóval végzett keresés és törlés ezután sikertelen. Végül a program megkísérli a megadott időlépést.

| Szerep | Index | Generáció | Eredmény fél másodperc után |
| --- | ---: | ---: | --- |
| Törölt test | 0 | 1 | Nincs találat |
| Megmaradó test | 1 | 1 | x = 19 |
| Új test | 0 | 2 | x = 33 |

A full a harmadik létrehozás elutasítását, a removed az első törlés sikerét jelzi. A staleFound és staleRemoved helyes működéskor hamis. Az accepted csak az utolsó időlépésre vonatkozik. A korábbi létrehozások és törlések külön műveletek, így negatív időlépésnél is érvényben maradnak.

## Azonosító és állapot

Az Empty két Free helyet hoz létre 1-es generációval. A Spawn az első szabad helyet választja, és Some ágon adja vissza az azonosítót. Megtelt tároló vagy nem véges komponens esetén az eredmény None. A Find a helyet és a generációt együtt ellenőrzi, és az aktuális test másolatát adja vissza. A Destroy csak pontosan egyező Live helyet törölhet.

A törléskor a generáció eggyel nő. A legnagyobb U64 értékű generáció törlése után a hely Retired állapotú, és többé nem foglalható le. A nulla érvénytelen generáció. A Recycle példa 0–1000 törlést fogad, ezt követően még egy entitást létrehoz. Az ezeres korlát a próbára vonatkozik.

Az azonosító egy adott tároló folyamatos életciklusán belül értelmezhető. Két külön világban előfordulhat ugyanaz az index és generáció. A tároló újrainicializálásakor vagy egy korábbi másolat visszaállításakor a kívül megőrzött azonosítókat el kell engedni. A rekordok kézzel is előállíthatók, ezért az azonosító nem jogosultsági bizonyíték. A generációkezelés garanciája az Empty után a modul műveleteivel kezelt állapotra vonatkozik.

## Képkocka és szünet

Az Entity.Step csak élő testeket mozgat. A World.Time üres tároló esetén is egyszer fut egy érvényes képkockára. Szünetben csak a felületi óra halad. Ha bármelyik test vagy óra eredménye nem véges, az eljárás az eredeti tárolót hagyja meg. A teszt ezt a második test túlcsordulásával is ellenőrzi.

A [felület és a mérések](entities-results.md) a python3 tools/docs_entities.py paranccsal állíthatók elő újra. A VM által mért objektumméret nem tartalmazza a futtató teljes memóriaigényét.
