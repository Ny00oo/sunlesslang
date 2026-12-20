# SLB4 · Bytes és fájlolvasás

Az [SLB3](slb3.md) táblái, bájtsorrendje és SHA-256 zárása megmaradnak. A négy kezdőbájt ASCII SLB4. A fordító a Bytes típus vagy az fs.read hatás jelenlétekor választja ezt a formátumot. A korábbi fájlokban a típusazonosítók változatlanok.

A típustáblában a 3-as kind a Bytes bejegyzést jelöli. A név kötelezően Bytes, az ágak száma nulla, a típus egyszer szerepelhet. A tárolt érték tulajdonolt bájtsorozat. A VLEN fogad Text és Bytes operandust, eredménye U64. Az EQ és NE azonos típusú Bytes értékeknél hosszt és tartalmat vizsgál.

A függvényenkénti 32 bites maszkszó értékei 0, 1 (console.write), 2 (fs.read) és 3 (mindkettő). A CALL céljának teljes maszkját le kell fednie a hívónak. A 32-es READ_ALL utasításnál kötelező a 2-es bit. A verem tetején U64 bájthatár, alatta Text útvonal található. Az utasítás ezeket egy Result<Bytes,IoError> értékre cseréli. Argumentuma az eredmény típusindexe. A betöltő ellenőrzi a két ágat és az IoError rekord egyetlen code:I32 mezőjét. A korábbi formátumokban a READ_ALL érvénytelen.

A gazda könyvtárfogantyúja, az engedély és a beolvasott adat nincs szerializálva. Az SLB4 ellenőrzése önmagában nem olvas be erőforrásokat.

## 0.4.4 · Tiszta bájtműveletek

A keretezés és a típustábla változatlan. Az új kódokhoz nincs új mező. Minden utasítás argumentuma az eredmény típusindexe, az fx maszkot nem bővítik. A régebbi futtató az ismeretlen utasítást elutasítja.

| Kód | Művelet | Verem a hívás előtt, jobbra a teteje | Eredmény |
|---|---|---|---|
| 33 | At | U64, Bytes | Option<U64> |
| 34 | Slice | U64, U64, Bytes | Option<Bytes> |
| 35, 36 | ReadU16LE, ReadU16BE | U64, Bytes | Option<U64> |
| 37, 38 | ReadU32LE, ReadU32BE | U64, Bytes | Option<U64> |
| 39, 40 | ReadU64LE, ReadU64BE | U64, Bytes | Option<U64> |

Az ellenőrző az eredmény Option típusát és a benne tárolt érték típusát is ellenőrzi. Az eltolást előbb a hosszhoz, a kért bájtszámot az ezután megmaradó tartományhoz hasonlítja a futtató. Így az eltolás és a hossz összeadása nem okozhat túlcsordulást. A None csak a tartományhibát jelzi. A memóriafoglalás hibája SL-R005 marad.

## 0.6.0 · Listák és írás

A 0.6.0 kibővíti a fenti maszkot. Az 1 a console.write, a 2 az fs.read, a 4 az fs.write bitértéke. Az SLB4 a 0–7 kombinációkat fogadja el, az SLB3 továbbra is csak a 0–1 értéket. Az 50-es WRITE_ALL veremrendje Text, Bytes, eredménye Result<Unit,IoError>. Az utasítás argumentuma az eredmény típusindexe. A 4-es bit a tartalmazó függvényen és a hívási lánc minden tagján kötelező. A gazda írási könyvtára nem része a modulnak.

A 6-os típuskód neve pontosan List<T>, ágszáma nulla. A betöltő T nevét a már ismert típusok közt oldja fel. Ismételt, előre mutató vagy 16 feletti mélységet eredményező bejegyzés érvénytelen. A lista nem rekord, nem változattípus, és nem Copy. ByteView és Option<ByteView> elem tiltott.

Az új VALUE műveleteknél a slot és minden mezőindex nulla. A táblázat veremsorrendben adja meg a bemeneteket. A betöltő a leírókat és a veremtípusokat is ellenőrzi.

| Kód | Név | Bemenet | Eredmény |
| ---: | --- | --- | --- |
| 39 | VLIST | üres | List<T> |
| 40 | VAPPEND | List<T>, T | List<T> |
| 41 | VLENGTH | List<T> | U64 |
| 42 | VAT | List<T>, U64 | Option<T>, csak Copy elem |
| 43 | VBYTES | List<U64> | Option<Bytes> |

Az index ellenőrzése U64 tartományban történik. A VBYTES az összes elemet ellenőrzi a bájttá alakítás előtt. A megosztott listatároló bővítése saját másolatot készít. Régi SLB4 futtató az új kódokat nem fogadja el. A korábbi fájlok olvasásához nincs szükség átalakításra.
