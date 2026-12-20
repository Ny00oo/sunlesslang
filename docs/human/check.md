# Forrásellenőrzés

A sunless check egy modul publikus és privát op deklarációit fogadja el. Az in lista I32 és Bool paramétereket tartalmazhat. A read, edit és fx kötelező és üres. A let a saját inicializálása után látható. A give típusa egyezik az out mezővel. A műveletnevek és az értéknevek külön névtérben szerepelnek. Az előrehivatkozás és a kölcsönös hívás megengedett. A beépített műveletek és típusok nevei foglaltak.

Az add, sub és mul két I32 értéket kap és I32 értéket ad. Az eq két azonos típusú értékből Bool eredményt képez. Az I32 tartományába eső egész literálok és a true, false literálok támogatottak. Az ellenőrző a számítást nem végzi el. A teljes nyelvi terv további szolgáltatásai még nem elérhetők.

## Parancsok

- sunless --version kiírja a verziót és a profilt.
- sunless check FILE emberi kimenetet ad. A hibák stderr-re kerülnek.
- sunless check --json FILE gépi jelentést ad a szabványos kimeneten.
- sunless check --ast FILE ugyanezt kiegészíti az operations tömbbel. A fields elemei a paraméterek, majd a let kötéseket tartalmazó rekordok. A give és a let kifejezésekben az args a rendezett gyereklista. Hibás program fája részleges lehet. Az unknown egy már jelzett hiba következménye.

A kilépési állapot 0 helyes, 1 forráshiba, 2 meghívási vagy fájlhiba. A 2-es állapothoz nincs JSON. Az elsődleges span és az opcionális related bájttartománya nullától indul, a záróhatár kizárt. A sor és az oszlop egytől indul. A snapshotId az eredeti fájl SHA-256 lenyomata. A séma, a forrásnév és a pillanatkép közös az összes diagnózishoz. A gépi felülethez UTF-8 útvonalakat használj.

## Korlátok

Legfeljebb 1 MiB, 32768 token, 1024 op, műveletenként összesen 512 paraméter és kötés, 96 kifejezésszint és 128 jelentett hiba. A fájlméret átlépése 2-es állapot. Az első lexikai hiba leállítja a további elemzést. Hibás deklaráció után a parser a következő op vagy pub jelölésnél próbálkozik újra. Az ellenőrzés teljes fájlon fut. A fa a kifejezések helyeit őrzi, a megjegyzéseket a forrásszöveg őrzi.

## Helyi módosítás előnézete

A tools/edit.py csak eleve helyes M1 forrás egyetlen give részfáját cseréli. A kérés operation mezője az op neve, path a nullától számozott argumentumindexek sora. Az üres lista a teljes give. A példában [1,0] az Advance szorzásának első argumentuma. Az expectedHash a kijelölt eredeti bájtok SHA-256 lenyomata. A replacement pontosan egy kifejezés, körülötte további szóköz nélkül. A segéd ellenőrzi a sémát, a két lenyomatot, az új fa határait és típusát. A sikeres eredmény a teljes javasolt fájl stdout-on. Hiba esetén 1 és szöveg stderr-en. Az SL-E001 elavult kérést jelez. A jogosultságkezelő koordinátor és a beépítés későbbi fázis. A segédnek ne irányítsd a kimenetét a bemeneti fájlra.
