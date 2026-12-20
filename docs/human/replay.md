# M5.4 · Visszajátszás három képkockán át

## Mi történik egy szünet alatt?

A projekt gyökeréből futtasd az alábbi parancsokat. Minden számpár egy üzemmódot és egy időlépést ad meg.

~~~sh
make
./sunless run examples/engine/src/App.sun ReplayFrames 1 0.5 0 1 1 0.5
~~~

A program létrehoz egy entitást (10, 2) pozícióval és (4, −2) sebességgel. A kezdőállapotból kétszer futtatja le a három lépést. A JSON history mezője az első futás mindhárom tervét és teljes jelenetét tartalmazza. A firstDifference értéke 0, ha az ismétlés minden lépése egyezik.

| Lépés | x | vx | Szimuláció | Felület |
| --- | ---: | ---: | ---: | ---: |
| 1. Gyorsítás, mozgás, eltolás | 13 | 5 | 0,5 | 0,5 |
| 2. Szünet | 13 | 5 | 0,5 | 1,5 |
| 3. Folytatás | 16,5 | 6 | 1 | 2 |

## Hogyan kereshető meg az első eltérés?

A CompareReplay először három számpárt rögzít, majd az utolsó három számpárral indítja újra ugyanazt a jelenetet.

~~~sh
./sunless run examples/engine/src/App.sun CompareReplay 0 1 0 2 1 1  0 2 0 1 1 1
~~~

Az eredmény 1. Az első szünet után a felület órája az egyik futásban 1, a másikban 2. A második szünet után mindkettőben 3, és a végállapot is azonos. A teljes történet összevetésével az első eltérés látható marad.

A 0 egyezést jelent, az 1, 2 vagy 3 az első eltérő eredmény sorszáma. Az ellenőrzés a tervre és a jelenetre vonatkozik. Két különböző bemenet is adhat azonos eredményt. Például ugyanazt az ütköző gráfot az ütemező az időlépéstől függetlenül elutasítja. A visszajátszás egyezése mellett is ellenőrizd a plan.code értékeket, ha minden lépésnek sikerülnie kell.

## A bemutató üzemmódjai

| Mód | Hatás |
| ---: | --- |
| 0 | Szünet, csak a felület órája halad |
| 1 | Gyorsítás, mozgás, eltolás |
| 2 | Mozgás, gyorsítás, eltolás |
| 3 | Rendezetlen hozzáférés, −4 |
| 4 | Körkörös függőség, −3 |
| 5 | Eltolás, gyorsítás, sebességellenőrzés |
| Egyéb | Ismeretlen feladat, −1 |

~~~sh
./sunless run examples/engine/src/App.sun ReplayFrames 1 0.5 5 2e38 2 0.5
~~~

A második lépésben a gyorsítás túlcsordul. A −6 kódú terv rögzül, a jelenet és mindkét óra az első lépés utáni állapotban marad. A harmadik lépés innen indul. A végeredmény x = 16.

## Beépítés a motorba

A [Replay.sun](../../examples/engine/src/Replay.sun) Input rekordja tetszőleges érvényes vagy hibás Scheduler.Graph értéket, szünetjelzőt és F32 időlépést fogad. A fenti módokat az App.sun alakítja át ilyen rekordokká.

- A Capture rögzíti az induló jelenetet, a három bemenetet és az eredményeket.
- A Play saját jelenetmásolaton dolgozik. Az eredmény minden lépés után a teljes regisztert, a két órát, a komponenseket és az ütemező tervét tartalmazza.
- A Verify a rögzített kezdőállapotból újraindítja a Play eljárást. A Difference a Sunless értékegyenlőségével hasonlítja össze a három eredménypárt.
- Újabb három lépéshez a history.third.scene használható kezdőállapotként.

A felvétel memóriában él. A CLI JSON kimenetét meg lehet őrizni, de az M5.4 nem olvas vissza felvételt fájlból. Az ellenőrzés Linux x86-64 rendszeren ugyanazon VM-verzióval történt. Más platformok közötti bitazonosságot nem vizsgáltunk.

[Eredmények](replay-results.md) · [API](../agent/replay-api.json) · [Ütemezés](scheduler.md) · [Tesztek](../../tests/replay.py)
