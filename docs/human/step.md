# M5.8 · Egy új bemenet, egy új képkocka

A Rolling.Step akkor hasznos, ha a következő bemenet előtt már szükség van az új jelenetre. A Rolling.Push továbbra is használható három ismert parancs együttes feldolgozására. Mindkét művelet ugyanazt a hat képkockás Window értéket frissíti.

## Próba a projekt gyökeréből

~~~sh
make
./sunless run examples/engine/src/App.sun StepFrames 1 7 false 0 0
./sunless run examples/engine/src/App.sun StepFrames 2 8 false 0 0
./sunless run examples/engine/src/App.sun StepFrames 2 8 true 1 1
~~~

A StepFrames első argumentuma a hat induló képkocka után végrehajtandó egyedi lépések száma. A második a keresett globális sorszám, a harmadik a módosítás jelzője. A két utolsó argumentum az új [üzemmód és időlépés](replay.md). A false jelző mellett a program ezeket figyelmen kívül hagyja.

| Próba | Elérhető sorszámok | Utolsó x | Mit látunk? |
| --- | --- | ---: | --- |
| 1 | 2–7 | 28,5 | Az első lépés kikerült, a hetedik már olvasható. |
| 2 | 3–8 | 28,5 | A nyolcadik lépés szünet, csak a felület órája halad. |
| 3 | 3–8 | 37,5 | A nyolcadik lépés helyére gyorsítás, mozgás és eltolás került. |

A selected a keresett jelenet, a latest az utolsó. A first és last az elérhető tartomány két széle. Minden parancs külön futás. A bemutató a 0–96 tartományon kívüli lépésszámra −5 kódot ad. Ez a korlát a parancssori próbára vonatkozik.

## A motorban

A [Rolling.Start](../../examples/engine/src/Rolling.sun) két háromlépéses felvétellel inicializálja az ablakot. Egy meglévő window és egy Replay.Input típusú item birtokában a léptetés Sunless hívása a Rolling modult H néven importáló eljárásban a következő.

~~~sunless
run status:I32 := (H.Step [item] [] [window])
~~~

A Step a sorszám és az előzmények ellenőrzése után meghívja a Replay.Advance eljárást a legutolsó jelenet másolatán. A két felvétel közötti határ egy hellyel előrelép. Az 1–3. és 4–6. felvételből így 2–4. és 5–7. lesz. A negyedik bemenet a hozzá tartozó tervvel és jelenettel együtt kerül át. A második felvétel új kezdőállapota a negyedik lépés utáni jelenet. A számláló és a lánc egyetlen értékadással változik.

A Restore és Revise minden egyedi lépés után a globális sorszámot várja. Egy sikertelen szimulációs lépés is kap sorszámot. Ekkor a jelenet változatlan marad, és a hibát az utolsó Checkpoint plan.code mezője őrzi. A Step saját eredménye a tárolás sikerét mutatja.

| Kód | Jelentés |
| ---: | --- |
| 0 | A tároló frissült. |
| −1 | Lejárt sorszám a lekérésnél vagy módosításnál. |
| −2 | Jövőbeli sorszám a lekérésnél vagy módosításnál. |
| −3 | Hatnál kisebb számláló vagy hibás előzmény. |
| −4 | A kért bővítés túlcsordítaná az U64 számlálót. |

A Step és a Push felváltva is használható. Az M5.7 hárommal osztható sorszámaira vonatkozó feltétel megszűnt. A számláló utolsó két szabad értékénél a Push már nem fér el, de a Step az U64 legnagyobb értékéig még működik. Hibánál az ablak változatlan.

## Melyik hívást érdemes választani?

A Step minden bemenet előtt újrajátssza a hat megtartott lépést az előzmények ellenőrzésére. Három Step így 21 ütemezőhívást, egy Push kilencet végez. Ha a köztes állapotokra nincs szükség, a Push kevesebb munkával ad azonos eredményt. A CLI mérése az inicializálás és a visszaolvasás további 12 hívását is tartalmazza.

A [tesztek](../../tests/step.py) mind a 216 üzemmódhármasra összehasonlítják a teljes ablakot, ideértve a kezdőállapotokat, parancsokat, terveket és jeleneteket. A 96 köztes próba a teljes történetet tároló Python referencia eredményével veti össze a választott és az utolsó jelenetet. A [mérési táblázat](step-results.md) a VM foglalásait és utasításait tartalmazza. Valós idejű határidőt ezek a mérések nem igazolnak.
