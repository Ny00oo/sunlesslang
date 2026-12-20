# M5.3 · Egy képkocka ütemezése

A projekt gyökeréből próbáld ki ugyanazt a három rendszert két sorrendben.

~~~sh
make
./sunless run examples/engine/src/App.sun RunFrame 1 2 3 -1 1 0 false 0.5
./sunless run examples/engine/src/App.sun RunFrame 1 2 3  1 1 0 false 0.5
~~~

A kiinduló pozíció (10, 2), a sebesség (4, −2). Az első tervben a gyorsítás 5-re növeli a vízszintes sebességet. A mozgás 2,5 egységet tesz hozzá az x koordinátához, az eltolás további 0,5-et. Így x = 13. A második tervben a mozgás még 4-es sebességgel számol, ezért x = 12,5.

## A gráf megadása

A PlanFrame első három argumentuma az A, B és C helyre rendelt rendszer kódja. Egy rendszer többször is előfordulhat. A következő három szám az AB, AC és BC párhoz tartozik, ebben a sorrendben. Az 1 a bal oldali helyet teszi előre, a −1 a jobb oldalit, a 0 elhagyja a közvetlen élt. A RunFrame ugyanezt a hat számot, majd a szünet jelzőjét és az időlépést várja.

| Kód | Rendszer | Pozíció | Sebesség |
| --- | --- | --- | --- |
| 1 | Mozgás a Motion.Integrate szerint | olvas és ír | olvas |
| 2 | Vízszintes gyorsítás, vx += 2 × dt | – | olvas és ír |
| 3 | Vízszintes eltolás, x += dt | olvas és ír | – |
| 4 | Véges sebességértékek ellenőrzése | – | olvas |

A [Scheduler](../../examples/engine/src/Scheduler.sun) az egész jelenetre vizsgálja a komponensfajtákat. Két olvasó együtt megengedett. Ha legalább az egyik rendszer írja a közösen használt komponenst, a két hely között irányított út kell. Az A → B → C lánc A és C sorrendjét is rögzíti. A vizsgálat akkor is elutasíthat egy tervet, ha az aktuális jelenetben senkinek sincs ilyen komponense. A végrehajtás mindig a legkisebb sorszámú, már futtatható helyet választja.

~~~sh
./sunless run examples/engine/src/App.sun PlanFrame 1 2 3 0 0 0
~~~

Itt a terv −4 kódot ad. A pair = 12 az A és B helyet jelöli, a resource = 2 a sebességet. A mozgás olvassa a gyorsítás által írt értéket. A hívó választhatja meg, hogy a gyorsítás az aktuális vagy a következő lépés mozgására hasson.

## A Plan értelmezése

| code | Jelentés |
| ---: | --- |
| 0 | Elfogadva. A first, second, third az 1-től számozott helyek sorrendje. |
| −1 | Ismeretlen rendszer. |
| −2 | Az él értéke kívül esik a −1, 0, 1 halmazon. |
| −3 | Körkörös függőség. |
| −4 | Rendezetlen hozzáférés. A pair az első érintett pár a 12, 13, 23 sorrendben. A resource 1 pozíciót, 2 sebességet jelöl. |
| −5 | Hibás időlépés vagy sikertelen órafrissítés. |
| −6 | A failedSlot helyen meghiúsult a végrehajtás. A tervezett sorrend megmarad. |

A használaton kívüli mezők nullák. A tervhibák az időellenőrzés előtt derülnek ki. A CLI futása sikeres lehet elutasított tervvel is, ezért automatizáláskor olvasd ki a code mezőt.

## Állapot és határok

A Scheduler.Frame egy helyi másolaton egyszer lépteti az órákat, majd a Components.Apply segítségével sorban futtatja a rendszereket. Szünetben csak a felület órája halad. A jelenet csak teljes siker után változik. A rollback próbában a második művelet túlcsordulása miatt az első eltolás és az órák frissítése is elmarad a visszaadott állapotból.

A prototípus egyszálú, pontosan három feladathelyet és két entitáshelyet kezel. A jelenetet a [komponensmodul](components.md) műveleteivel kell létrehozni és szerkeszteni. A regiszterbe kézzel beírt Live testek nem részei ennek a modellnek. Az ütemező nem végez automatikus hozzáférés-elemzést a forráskódon.

[Próbák](scheduler-results.md) · [Forrás](../../examples/engine/src/App.sun) · [Referenciaellenőrzés](../../tests/scheduler.py)
