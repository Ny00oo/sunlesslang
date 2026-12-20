# Ellenőrzött forrástérkép

A Sunless könyvtárban a make után futtasd a példát. A build-map új SLB fájlt kér. Már létező modul esetén másik célnevet használj. A térképet a szabványos kimenetre írja.

~~~sh
./sunless build-map examples/sourcemap/App.sun demo.slb >demo.map.json
python3 tools/regress.py examples/sourcemap/suite.json demo.slb --report-version 3 >report.json
python3 tools/locate.py demo.map.json demo.slb report.json --root examples/sourcemap --show-source
~~~

A második parancs szándékosan 1-es kóddal tér vissza az empty eset miatt. A harmadik parancsban a 0 a forrásazonosság sikeres ellenőrzését jelzi. Az eredeti osztási hiba ettől még fennáll.

| Keret | Fájl | Sor | Oszlop |
| --- | --- | ---: | ---: |
| MathOps.Divide | MathOps.sun | 5 | 9 |
| Score | App.sun | 6 | 11 |

## A térkép tartalma

A [séma](../../spec/profile/source-map.schema.json) szerinti külön JSON-fájl az egész SLB SHA-256 lenyomatát, a fordítási pillanatkép azonosítóját és a betöltött források SHA-256 lenyomatát tartalmazza. A functions elemei a konkrét művelethez tartozó forrás indexét és a félig nyílt [start, stop) utasítástartományt adják meg. A positions tömbben a nullától induló pc indexhez egytől számozott sor és oszlop tartozik. Beépített modulhoz nincs külső forráskivonat. A térkép nem tartalmaz forrásszöveget vagy abszolút útvonalat.

A build-map a modulnévnek megfelelő fájlnevet várja. Egy Foo.Bar nevű modul útvonala Foo/Bar.sun a forrásgyökér alatt. Szükség esetén a fordításnál a --root DIR a build-map elé kerül. A locate.py --root argumentuma ugyanennek a forrásfának a jelenlegi gyökere. A --role baseline az alapverzióhoz tartozó modult és térképet választja a jelölt helyett.

## Ellenőrzés és hibakezelés

A locate.py összeveti a modul, a térkép és a v3 jelentés azonosítóit. A helyi forrásokat komponensenként nyitja meg szimbolikus link követése nélkül. A változatlan fájlok másolatából újrafordítja a térképet. A forrásfában észlelt egyetlen eltérés is letiltja az összes kivonatot. Egyezéskor a --show-source legfeljebb 161 kódpontot ad egy sorból. A first_column az első látható karakter egytől számozott oszlopa. A korábbi fordítóverzióval készült térkép ellenőrzéséhez az eredeti fordító szükséges lehet, a SUNLESS környezeti változóval választható ki.

| Kód | Jelentés |
| --- | --- |
| 0 | A teljes térkép újra előállt, verified igaz. |
| 1 | A forrás megváltozott vagy elérhetetlen. Az issues felsorolja az érintett fájlokat, a helyek ellenőrizetlenek. |
| 2 | Hibás bemenet, eltérő modul, ellentmondó keret vagy sikertelen újrafordítás. |

A lenyomatok az egyezést ellenőrzik. A térkép és a jelentés eredetét nem hitelesítik. Csak megbízható forrásgyökérrel használd. A kódhely a végrehajtott utasítást azonosítja, a hibás adat korábban is keletkezhetett.

[Minta térkép](../agent/source-map.json) · [Feloldott hívási lánc](../agent/locations.json)
