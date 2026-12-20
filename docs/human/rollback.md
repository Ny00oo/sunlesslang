# M5.5 · Folytatás mentett képkockáról

## Mi történt volna a szünet helyett?

A bemutató eredeti futásában a gyorsítást egy másodperces szünet, majd további gyorsítás követi. Az első lépés végétől folytatjuk, és a szünet helyén fél másodpercig előbb mozgatunk, majd gyorsítunk.

~~~sh
make
./sunless run examples/engine/src/App.sun RollbackFrames 1  1 0.5 0 1 1 0.5  4 1 2 0.5 1 0.5
~~~

A pontot az eredeti három bemeneti pár és az alternatív három pár követi. Egy pár a [bemutató üzemmódja](replay.md) és az időlépés. Mindkét sorozatban a teljes három képkocka sorszáma érvényes. Az új sorozat első párja itt szándékosan körkörös függőséget tartalmaz. Ez a pár kimarad, mivel az első képkockát már rögzítettük.

| Lépés | Eredeti x | Új x | Eredeti vx | Új vx |
| --- | ---: | ---: | ---: | ---: |
| 1 | 13 | 13 | 5 | 5 |
| 2 | 13 | 16 | 5 | 6 |
| 3 | 16,5 | 20 | 6 | 7 |

Az eredményben a code és a mismatch egyaránt 0. A firstDifference értéke 2. Az új ág eltér az eredetitől, és pontosan egyezik az új bemenetekkel az elejétől lefuttatott ellenőrzéssel.

## A pont jelentése

| Pont | Visszaállított állapot | Újraszimulált lépések |
| ---: | --- | --- |
| 0 | Induló jelenet | 1, 2, 3 |
| 1 | Az első lépés után | 2, 3 |
| 2 | A második lépés után | 3 |
| 3 | Végállapot | Nincs |

Szünet és sikertelen képkocka is foglal sorszámot. A hibás második képkocka kijavításához az 1-es pontot válaszd. A 2-es pont megőrzi a hibás tervet és a hozzá tartozó változatlan jelenetet.

## A két eljárás

A [Replay.Restore](../../examples/engine/src/Replay.sun) közvetlenül átmásolja a mentett jelenetet a szerkeszthető célba. A regiszter generációi, az opcionális komponensek és mindkét óra együtt állnak vissza. Érvénytelen sorszámra false értéket ad, a cél változatlan marad. A közvetlen másolás a sorszámot ellenőrzi. Külsőleg szerkesztett felvétel teljes történetét használat előtt a Replay.Verify eljárással vizsgáld meg.

A Replay.Rollback helyi másolaton folytatja a futást. A Branch.recording újra felhasználható felvétel, amely az eredeti bemeneteket a választott pontig megőrzi. Minden további lépés a replacement megfelelő helyéről olvas. Az eredeti felvétel változatlan marad. A RollbackFrames parancssori példa az eredményből a diagnosztikát és a teljes képkockatörténetet adja vissza.

| code | Jelentés | Visszaadott felvétel |
| ---: | --- | --- |
| 0 | A teljes újrajátszás megerősítette az ágat | Új ág |
| −1 | A sorszám a 0–3 tartományon kívül esik | Eredeti |
| −2 | Az ellenőrzés eltérést talált a létrehozott ágban | Eredeti |

A firstDifference az eredeti és az elfogadott ág első eltérő tervét vagy jelenetét jelöli. A mismatch az ellenőrzés első eltérését jelöli −2 esetén. A 0 mindkét mezőben az eltérés hiányát vagy az adott mező mellőzését jelenti. Mindig először a code mezőt vizsgáld. A képkockák saját plan.code értékei külön jelzik a szimulációs hibákat.

## Az ellenőrzés költsége és határa

A folytatás 3 − pont darab ütemezőhívást használ. Az ellenőrzés további három lépést végrehajt az induló jelenettől. A CLI az eredeti felvételt is helyben állítja elő, így érvényes pontnál összesen 9 − pont hívás mérhető. Az új ág ellenőrzése a megőrzött történetre és az új lépésekre terjed ki. A lecserélt mentések hibáit az újraszámítás megszüntetheti. Az ellenőrzés ugyanazt a motort futtatja, így egy következetesen ismétlődő számítási hibát önmagában nem tár fel.

A prototípus három képkockát tart memóriában. Az ágak lemezre mentését és hálózati szinkronizálását ez a verzió nem kezeli.

[12 próba](rollback-results.md) · [API](../agent/rollback-api.json) · [Referencia és hibatesztek](../../tests/rollback.py)
