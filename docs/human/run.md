# Sunless M2 · Fordítás és végrehajtás

A parancsokat a projektkönyvtárból futtasd. A check az M1 visszamenőleg kompatibilis profilja. Az M2 fájlokhoz a check2 parancsot használd.

~~~sh
./sunless check2 --json examples/m2.sun
./sunless run examples/motion.sun Advance 10 4 2
./sunless build examples/m2.sun simulation.slb
./sunless verify simulation.slb
./sunless exec simulation.slb Factorial 5
./sunless exec simulation.slb SumBelow 4
./sunless exec simulation.slb Swap 1 2
~~~

A várt számok 18, 120 és 6. A Swap az x=2, y=1 állapotot adja vissza. A build csak új fájlt hoz létre. Újrafordításhoz válassz szabad nevet. Az exec önállóan a modulból fut, a .sun fájlt nem olvassa. A run ugyanezt a veremgépet és ellenőrzést használja lemezre írás nélkül.

## Motorpróba · G0

Az idő ezredmásodpercben, a pozíció ezred egységben értendő. A Tick argumentumai a paused, dt, velocity, x és ui. A következő hívásnál a korábbi kimenetből kell átadni az állapotot.

~~~sh
./sunless run examples/m2.sun Tick true 500 4 10000 2000
./sunless run examples/m2.sun Tick false 250 4 10000 2500
~~~

Az első hívásban x=10000, ui=2500. A másodikban x=11000, ui=2750. A szünet alatt eltelt időt a hívó nem adja hozzá a következő lépéshez. A próba egyetlen objektumot modellez. Az ECS ütemező és a lebegőpontos mozgás későbbi feladat.

## Nyelvi részhalmaz

- Egy modul, op, system és szinkron proc. Az M1 típusain kívül Unit és unit is használható. A modulon belüli helyi tesztparancs privát deklarációt is meghívhat.
- Az argumentumok sorrendje in, read, edit. Az érték I32, true, false vagy unit. A read csak megnevezett élő helyet fogad a Sunless-hívásban. Egy edit hely nem ismétlődhet és nem lehet egyidejű read argumentum. Az fx lista üres.
- Aritmetika és összehasonlítás az add, sub, mul, div, rem, neg, min, max, eq, ne, lt, le, gt és ge műveletekkel. A not, and, or és if Bool feltétellel működik. Az if csak a kiválasztott ágat értékeli ki. Az and és or rövidzáras.
- Egy proc törzsében let, var, set, when/else, while, for/from/until, return és run szerepelhet. A for felső határa kizárt. A proc végén kötelező a give. A run három listával hív meg proc vagy system deklarációt. Példa egy proc törzsén belül két módosítható I32 változóhoz: run done:Unit := (Swap [] [] [a b]).
- A next minden edit célhoz pontosan egy új értéket ad. A számítás a régi állapotot olvassa. A hiba nem ad részleges eredményt.

A check2 --json formátumát a spec/diagnostics/report.schema.json írja le. A check2 nem ellenőrzi a bájtkód erőforráskorlátait. A teljes fordításhoz build vagy run kell. Ha nincs edit paraméter, az eredmény egy skalár. Különben a result és edit mezőt tartalmazó JSON objektum készül, a Unit itt null. A hibák stderr-re mennek.

## Helyi kontextus

~~~sh
./sunless describe examples/motion.sun Unchanged
python3 tools/context.py examples/m2.sun Tick
python3 tools/context.py examples/m2.sun Tick --human
~~~

A describe az ellenőrzött aláírást és a közvetlen felhasználói hívásokat adja. Az utasításlistában szereplő hívások a feltételes ágakból is bekerülnek. A Python segéd hozzákapcsolja a deklaráció fajtájához tartozó közös szerződést és az ellenőrző tesztek nevét. A helyi lekérdezés egy megnevezett szimbólumra szűkít, nem többprojektes adatbázis. A tools/edit.py továbbra is az M1 give részfáit kezeli.

## Korlátok és hibák

A forrás M1 szerinti méretkorlátai érvényesek, külön 96 blokk és 96 kifejezésszinttel. A 512 helybe a paraméterek és a for ciklus két belső helye is beleszámít. A modul legfeljebb 1024 függvényből, 65536 utasításból állhat. A függvény és edit neve legfeljebb 255 bájt. Keretenként 1024 veremérték, futásonként 128 keret és 1 000 000 utasítás engedélyezett.

A 0 siker, 1 forrás- vagy szimbólumhiba, 2 meghívási, fájl- vagy argumentumhiba, 3 elutasított modul, 4 futási hiba. A hibás vagy nem olvasható SLB1 modul SL-B001. SL-R001 egész túlcsordulás, SL-R002 nullával osztás, SL-R003 utasításkeret, SL-R004 hívásmélység. A futási hiba a hívási lánc neveit és a forráshelyeket is közli. Az ellenőrzés nem helyettesíti a folyamat elkülönítését.
