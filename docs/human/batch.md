# Három stratégia sorozatmérése

Linux x86-64 rendszeren ugyanaz a modul három külön Sunless ciklust futtatott. Egy folyamat egy stratégiával 256 mintahármast kért ugyanarról a sorról. Minden iteráció újra megnyitotta és lezárta a fájlt. A ciklus minden eredményt összevetett az elsővel, a mérőprogram a várt színeket a bemeneti bájtokból számolta. A számlálók a teljes ciklusra ellenőrizték az olvasásokat és a felszabadításokat.

Két bemelegítő sorozat után módszerenként 11 mért sorozat következett forgó sorrendben. Az idő egy sorozat mediánja 256-tal osztva. Tartalmazza a folyamatindítást, modulbetöltést és az eredményellenőrzést is. A VM-csúcs az egész ciklusra vonatkozik. A bájt és a ReadAt egy hívásra vonatkozik a fejléccel együtt. Az eredmények meleg gyorsítótárral készültek. [Nyers adatok](../bench-balanced.json)

| Oszlopok | Eljárás | Bájt | ReadAt | VM-csúcs bájtban | µs / hármas |
| --- | --- | ---: | ---: | ---: | ---: |
| 0, 1, 2 | SampleRow | 40 | 2 | 860 | 43,012 |
| 0, 1, 2 | SampleAdaptive | 40 | 2 | 860 | 44,289 |
| 0, 1, 2 | SampleBalanced | 40 | 2 | 860 | 47,065 |
| 0, 1, 3 | SampleRow | 44 | 2 | 864 | 44,607 |
| 0, 1, 3 | SampleAdaptive | 40 | 3 | 1332 | 51,817 |
| 0, 1, 3 | SampleBalanced | 44 | 2 | 864 | 45,288 |
| 0, 9, 15 | SampleRow | 92 | 2 | 912 | 48,422 |
| 0, 9, 15 | SampleAdaptive | 40 | 4 | 1316 | 54,098 |
| 0, 9, 15 | SampleBalanced | 92 | 2 | 912 | 49,169 |
| 0, 8, 16 | SampleRow | 96 | 2 | 916 | 48,204 |
| 0, 8, 16 | SampleAdaptive | 40 | 4 | 1316 | 52,309 |
| 0, 8, 16 | SampleBalanced | 68 | 3 | 1360 | 52,385 |
| 0, 10, 20 | SampleRow | 112 | 2 | 932 | 43,927 |
| 0, 10, 20 | SampleAdaptive | 40 | 4 | 1316 | 53,989 |
| 0, 10, 20 | SampleBalanced | 40 | 4 | 1316 | 52,581 |
| 0, 9, 262143 | SampleRow | 1048604 | 2 | 1049424 | 83,166 |
| 0, 9, 262143 | SampleAdaptive | 40 | 4 | 1316 | 52,387 |
| 0, 9, 262143 | SampleBalanced | 72 | 3 | 1364 | 53,851 |
| 262143, 0, 131072 | SampleRow | 1048604 | 2 | 1049424 | 86,952 |
| 262143, 0, 131072 | SampleAdaptive | 40 | 4 | 1316 | 54,607 |
| 262143, 0, 131072 | SampleBalanced | 40 | 4 | 1316 | 53,749 |

## Értelmezés

A 0, 1, 3 esetben a SampleBalanced négy további bájttal megtakarított egy olvasást. A VM-csúcs 1332-ről 864 bájtra csökkent a SampleAdaptive eljáráshoz képest. A 0, 9, 262143 esetben a 32 további bájtért megtakarított olvasás mellett az idő és az objektumok csúcsmérete egyaránt nőtt. A modell pontszáma becslés. A 64 pontos súly nem hardverfüggetlen optimum.

Ha a kért bájtok számát kell minimalizálni, válaszd a SampleAdaptive eljárást. Ha kis hézagokat is megengedhetsz, a SampleBalanced korlátozza az összes beolvasott pixeladatot. Ismerten rövid, összefüggő tartományra a SampleRow egyszerűbb.
