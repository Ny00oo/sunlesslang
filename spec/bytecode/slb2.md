# SLB2 · Sunless 0.3.1

Az SLB2 a Sunless M3 típusaihoz szükséges információkat önállóan tárolja. A build az M2 nyelvi elemekre korlátozódó programhoz SLB1-et, az új nyelvi elemek használatakor SLB2-t ír. Mindkettő kiterjesztése .slb. A verify és az exec az első négy bájtból azonosítja a verziót. A 0.3.0-s vagy régebbi futtatóhoz továbbra is SLB1 szükséges.

## Fájlszerkezet

A teljes méret legfeljebb 4 MiB. A számmezők alapértelmezésben négybájtos little-endian egész számok. Az ICON operandusa előjeles. A számlálók, indexek és forráshelyek nemnegatívak. A szöveg egy méretmezőből és pontosan annyi UTF-8 bájtból áll, lezáró nulla nélkül. Nincs igazítási kitöltés. A fájl nem tartalmaz nyers C-mutatókat vagy C-struktúrákat.

| Sorrend | Adatok |
|---|---|
| 1 | Négy bájt, hexadecimálisan 53 4C 42 32. Ezután a függvények és utasítások száma. |
| 2 | A típustábla kizáró felső indexe, majd a 8-tól kezdődő típusok leírása növekvő azonosító szerint. |
| 3 | Az SLB1 függvénytáblája kibővített típusazonosítókkal. A függvényhatárok utasításindexek. |
| 4 | Utasításfolyam. Minden utasítás négy szóval kezdődik, majd a VALUE és az UNPACK saját változó hosszúságú adatai következnek. |
| 5 | Az összes előző bájt SHA-256 lenyomata 32 nyers bájton. További adat tilos. |

Az [SLB1 leírás](format.md) határozza meg a függvénytábla mezőit és a 0–23. utasításokat. Mindkét verzióban az opcode, operandus, forrássor és oszlop egyenként négy bájt. A forráshelyek egytől számozottak. Az ugrások a modulon belüli utasításindexeket használják, a változó hosszú rekordok nem befolyásolják a célindexet.

## Típusok

A 0 érvénytelen. A beépített azonosítók 1 I32, 2 Bool, 3 Unit, 4 F32, 5 F64, 6 Text és 7 U64. Az első saját típus 8, a felső határ legfeljebb 128. Egy leírás tartalma sorrendben a típusnév, a fajta és az ágak száma. A 0 fajta címkézett unió vagy Option, az 1 rekord, a 2 Result.

Minden ághoz egy név, mezőszám és név–típusazonosító párok tartoznak. A rekord pontosan egy névtelen ág. Az Option sorrendje Some és None, egy és nulla mezővel. A Result sorrendje Ok és Err, mindkettő egy mezővel. A beépített generikus típusok mezőneve üres. Nevük a típusargumentumokból visszaállítható. Az ágak és mezők száma egyenként legfeljebb 16, a név hossza legfeljebb 95 bájt. Hivatkozni csak kisebb azonosítójú típusra lehet. A betöltő újraszámolja a mélységet és a másolhatóságot.

## Kiegészítő utasítások

| Kód | Név | Operandus és működés |
|---|---|---|
| 24 | VALUE | Az operandus a saját utasításindex. Külön leíró alapján konstans vagy típusos művelet eredménye kerül a veremre. |
| 25 | MOVE | Helyi index. Az érték a veremre kerül, a régi hely kiürül. |
| 26 | CLEAR | Helyi index. Az ott élő értéket elengedi. |
| 27 | ISTAG | Ágindex. A verem tetején maradó unió címkéjéből Bool értéket ad. A következő utasítás JZ. |
| 28 | UNPACK | A saját utasításindex után három további szó adja az első lokális helyet, a mezők számát és az ágindexet. Az aktív ág mezőit a megadott helyekre köti. |
| 29 | TRYOK | Nulla operandus. A sikeres Result értékéből kiemeli az Ok adatát. |
| 30 | TRYERR | Nulla operandus. Azonos hibatípus mellett a hívó művelet kimeneti Result típusára vált. |

### VALUE

A négy extra szó a műveletkód, az eredménytípus, a kiválasztott mező vagy ág indexe, valamint a bemenetek száma. Bemenetenként két szó következik, a típus és a célmező sorszáma. A fel nem használt indexek nullák. Legfeljebb 17 bemenet engedélyezett, így egy eredeti rekord és 16 csereérték is elfér.

| Kód | Jelentés |
|---|---|
| 5–18 | Az SLB1 aritmetikai és összehasonlító műveleteinek típusos változata. A megengedett bemenetet a művelet és a profil együtt határozza meg. |
| 32 | Számkonstans. Mindig 8 bájt következik, alsó szó először. Az U64 teljes bitmintája, az F64 bináris64 bitmintája vagy az F32 bináris32 bitmintája nulla felső szóval. A literál véges. |
| 33 | Text konstans. Egy hosszmezős, már dekódolt UTF-8 szöveg következik. A forrásbeli escape-eket a fordító oldja fel. |
| 34 | make. Minden célmező pontosan egyszer szerepel. |
| 35 | with. Első bemenet a régi rekord, a többi különböző mezőkhöz tartozik. |
| 36 | tag. Az ágindex és az ág mezőinek sorrendje határozza meg a bemeneteket. |
| 37 | get. Egy rekordból a kijelölt, másolható mezőt adja. |
| 38 | byteLength. Text értékből U64 bájthosszt képez. |

## Ellenőrzési sorrend

A fájlhossz, a lenyomat, az azonosító és a táblák határainak vizsgálata után a futtató ellenőrzi a neveket, típussorrendet, mezőket, operandusokat, kódhatárokat, majd a belépéstől elérhető utakat. Az összefutásoknál a verem magassága és típussora egyezik. SLB2-nél csak a paraméterek inicializáltak belépéskor. Egy lokális hely olvasása minden beérkező úton érvényes értéket igényel. A MOVE és a CLEAR megszünteti az elérhetőséget. A visszatéréskor az edit helyeken élő értéknek kell lennie.

Az ISTAG és a JZ ellenőrzése együtt történik. A feltételes elágazás útjain a lehetséges címkék köre szűkül. Az UNPACK és a try két ága csak igazoltan megfelelő címkével érhető el. Az exec is futtatja a teljes betöltési ellenőrzést. Elutasításkor SL-B001 és 3-as kilépési állapot várható. A SHA-256 az adat változását érzékeli, a szerzőt nem hitelesíti. A VM nem helyettesít folyamatizolációt.

## Megismételhető próba

~~~sh
./sunless build examples/m3.sun sajat.slb
./sunless verify sajat.slb
./sunless exec sajat.slb Integrate 0.5 4,-2,6 10,20,30
./sunless exec sajat.slb Checked false
~~~

Az első parancs új fájlnevet kér. A kiadási minta közvetlenül futtatható az examples/m3.slb útvonalon. A tests/slb2.py külön Python-olvasóval ellenőrzi a mezőpozíciókat, a hibatűrés vizsgálatához olyan módosított modulokat is használ, amelyekhez újraszámolja az ellenőrzőösszeget.

## M4.1 kapcsolás

A függőségből származó művelet vagy névvel deklarált típus a teljes modulút és a rövid név ponttal összefűzött alakját kapja. A kezdőmodul nevei rövidek maradnak. A függvénynevek szabálya az SLB1-re is vonatkozik. A hívások továbbra is táblabeli indexekkel működnek. A modulút és a láthatóság ellenőrzése fordításkor történik. Az exec csak rövid belépési nevet fogad el. A 0.4.0 betölti a régi fájlokat, a korábbi betöltők elutasíthatják a pontot tartalmazó új neveket.
