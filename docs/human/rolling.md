# M5.7 · Gördülő előzménytár

Az M5.8 verziótól a [Rolling.Step](step.md) egyedi frissítést is támogat. Az alábbi példák a háromlépéses Push műveletet mutatják be.

## A negyedik képkocka visszaállítása

A projekt gyökeréből futtasd a következő próbákat.

~~~sh
make
./sunless run examples/engine/src/App.sun RollingFrames 1 4 false 0 0
./sunless run examples/engine/src/App.sun RollingFrames 1 3 false 0 0
./sunless run examples/engine/src/App.sun RollingFrames 1 10 false 0 0
~~~

Az első argumentum a háromlépéses bővítések száma. A második a keresett globális sorszám. A harmadik azt jelzi, hogy módosítjuk-e ezt a lépést a visszaállítás előtt. Az utolsó két argumentum az új [üzemmód és időlépés](replay.md), amelyeket a false jelző mellett a program figyelmen kívül hagy.

A kezdő hat lépés után a fenti próbák mindegyikében három újabb lépés következik. A 4–9. képkockák érhetők el. A 4. képkocka x értéke 20, a 9. képkockáé 33. A 3. már lejárt, a 10. még nem készült el.

| Bővítések | Első felvétel | Második felvétel | Frissen kivezetett lépések |
| ---: | --- | --- | --- |
| 0 | 1–3 | 4–6 | – |
| 1 | 4–6 | 7–9 | 1–3 |
| 2 | 7–9 | 10–12 | 4–6 |
| 32 | 97–99 | 100–102 | 94–96 |

A JSON first és last mezője a két szélső elérhető sorszám. A selected a keresett lépés utáni teljes jelenet Some értékben, hiba esetén None. A latest az utolsó jelenet. A visszaolvasás nem rövidíti meg a történetet.

## Módosítás globális sorszám alapján

~~~sh
./sunless run examples/engine/src/App.sun RollingFrames 2 7 false 0 0
./sunless run examples/engine/src/App.sun RollingFrames 2 7 true 0 1
~~~

Az első próba változatlanul hagyja a 7. lépést. A második egy másodperc szünetet tesz a helyére. A 12. képkocka x koordinátája így 42 helyett 37,5. A korábbi módosítás hatása akkor is megmaradhat a világban, amikor maga a módosított lépés később már kikerült az előzménytárból.

## Beépítés

A [Rolling modul](../../examples/engine/src/Rolling.sun) Window rekordja az utolsó globális sorszámot és egy [Replay.Chain](chain.md) értéket tárol. A sorszám U64, az első lépés 1. Szünet és elutasított képkocka is foglal sorszámot.

- A Start induló jelenetből és két külön Tape értékből készíti el az 1–6. lépést.
- A Push ellenőrzi a számlálót és a régi láncot. A korábbi második felvétel lesz az első. A hozzáadott három parancs a legutolsó jelenetből indul. A számláló és a lánc egyetlen értékadással változik.
- A Locate az elérhető globális sorszámhoz 1–6 közötti helyet ad. A számláló helyességét ellenőrzi, a felvételeket a Restore és a Revise vizsgálja.
- A Restore a teljes céljelenetet cseréli le, beleértve a regisztert és az órákat.
- A Revise egy megtartott bemenetet cserél. A Replay.Revise újraszámolja a következményeket, és mindkét történetet ellenőrzi. Siker esetén a frissített lánc kerül az ablakba. Az eredeti ág megőrzéséhez a hívó előtte készíthet másolatot.

## Visszatérési kódok

| Kód | Jelentés |
| ---: | --- |
| 0 | Sikeres tárolóművelet. A Locate siker esetén a helyet adja vissza. |
| −1 | A sorszám az elérhető tartomány előtt van. A 0 is ide tartozik. |
| −2 | A kért képkocka még nem készült el. |
| −3 | Érvénytelen számláló vagy sikertelen történetellenőrzés. |
| −4 | A következő három lépés már túllépné az U64 tartományát. |
| −5 | A CLI példában a bővítések száma kívül esik a 0–32 tartományon. |

Hibánál a cél változatlan marad. A 0 kód érvényes történetet jelez. Ebben lehet olyan képkocka, amelynek az ütemező elutasította a végrehajtását. Az okot az adott Checkpoint plan.code mezője tárolja.

## Kapacitás és költség

A bemutató minden indításkor új jelenetet készít, és ugyanazt a három bemenetet ismétli. A motorban minden Push más Tape értéket kaphat. A 32 bővítés a bemutató korlátja. A rendszer a háromlépéses csoportok határán frissül. A hat visszakereshető eredmény mellett a két felvétel saját induló jelenetet is tartalmaz. Az első felvétel kezdeti állapota a már kivezetett lépések közvetlen lekérésére nem jogosít.

Egy Push hat korábbi és három új lépést futtat. A régi ablakok külön másolatainak megőrzése növelheti a memóriahasználatot. A [mérések](rolling-results.md) a VM által követett foglalásokra vonatkoznak. A [tesztek](../../tests/rolling.py) a teljes sorozatot tároló Python referencia eredményével is összevetik a jeleneteket.
