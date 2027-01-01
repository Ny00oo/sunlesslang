# SLB1 · Sunless bájtkód, első kísérleti formátum

A fájl legfeljebb 4 MiB. Minden szám négy bájt, little-endian sorrendben. Az ICON operandusa előjeles, kettes komplemensű I32. A többi mező értéke nemnegatív. A név négybájtos hosszból és 1–255 ASCII bájtból áll, lezáró nulla nélkül. Névkezdet betű vagy aláhúzás, utána számjegy is megengedett.

1. Fejléc. A négy nyers bájt SLB1, majd a függvények és az utasítások száma.
2. Függvénytábla forrássorrendben. Rekordonként név, kizáró felső utasításindex, összes paraméter száma, in és read együttes száma, összes helyi slot száma, visszatérési típus. Ezt követi minden slot típusa és az edit paraméterek neve sorrendben. A típusjelek 1 I32, 2 Bool és 3 Unit. Az első függvény a 0. utasításnál kezdődik, a többi az előző végén.
3. Utasításonként műveleti kód, operandus, forrássor és oszlop. A pozíciók 1-től, az indexek 0-tól indulnak. A használaton kívüli operandus mindig 0.
4. A megelőző bájtok SHA-256 lenyomata 32 nyers bájton. Ez a sérülés ellenőrzésére szolgál. A kiadó személyazonosságát nem igazolja.

| Kód | Utasítás | Hatás |
|---|---|---|
| 0, 1, 2 | ICON, BCON, UCON | I32, 0/1 Bool vagy Unit a veremre |
| 3, 4 | LOAD, STORE | Helyi indexről olvas, illetve azonos típusú értéket vesz le és tárol |
| 5–12 | ADD, SUB, MUL, DIV, REM, NEG, MIN, MAX | I32 eredmény. A NEG egy, a többi két operandust fogyaszt. |
| 13–18 | EQ, NE, LT, LE, GT, GE | Két értékből Bool. EQ és NE bármely két egyező típusra, a többi I32-re. |
| 19 | NOT | Bool negálása |
| 20, 21 | JZ, JMP | JZ levesz egy Bool értéket és hamisnál ugrik. JMP mindig ugrik. A cél abszolút index a függvényen belül. |
| 22 | CALL | A megadott függvény paramétereit leveszi, az eredményt és az edit értékeket sorrendben visszateszi |
| 23 | RET | A függvény egyetlen eredménnyel fejeződik be |

A hívó balról jobbra teszi fel az argumentumokat. A keret induláskor üres operandusvermet, másolt paramétereket és nullázott többi helyet kap. A forrásból fordított rendszer az összes új érték kiszámítása után fordított sorrendben tárolja az eredményeket. A hívó csak sikeres visszatéréskor kap új értékeket. Az M2-ben a hibák az egész futást megállítják.

A betöltő ellenőrzi a méreteket, neveket, határokat, verziót és lenyomatot. A verifier minden utasítás operandusát ellenőrzi, majd függvényenként a belépéstől elérhető vezérlési utakon követi a verem magasságát és típusait. Az összefutásoknál azonos állapot szükséges. Függvényhatáron túlfutás és veremalulcsordulás tiltott. A futtató a szerkezetileg érvényes végtelen ciklust lépéskorláttal szakítja meg. A formátum nem tartalmaz jogosultságokat, forráskódot vagy általános gépi címeket. A forrásnyelv láthatósági szabályait a fordító ellenőrzi.

Az M4.1 minősített műveletneveit az [SLB2 kapcsolási szabálya](slb2.md) írja le.

## 0.4.5 · Generikus műveletek

A fordító a generikus op minden igényelt típuslistájához egy ellenőrzött, konkrét függvényt ad ki. A függvénynév az eddigi minősített név, amely után szögletes típusargumentumlista állhat, például Utility.Twice<I32> vagy Id<Option<Text>>. A nevek beolvasása kiegyensúlyozott zárójeleket és nem üres, vesszővel elválasztott típusneveket követel. Az ilyen függvény belső CALL célpont. Az exec közvetlen belépési neve továbbra is rövid azonosító.

A táblák, az utasítások, a hívási indexek és a fejlécformátum változatlanok. Sablon, szimbolikus típus és futás közbeni típusválasztás nem kerül a bájtkódba. A korábbi betöltők elutasíthatják az új neveket. A példányokat tartalmazó programhoz a 0.4.5-ös vagy újabb VM szükséges.

## M4.7 · Konkrét rekordpéldányok

A táblában a teljes név szerepel, például Geometry.Pair<Geometry.Vector3<I32>>. Az argumentumok sorrendje jelentős. A belső típusok megelőzik a rájuk hivatkozó külső rekordot. A betöltő ellenőrzi a név szerkezetét, az argumentumok típusneveit és a mezőindexeket. A sablon és megkötései fordításkor maradnak, így a betöltő nem ellenőrzi újra a forrásbeli megkötéseket. Az SLB2–SLB4 bináris elrendezése változatlan. A régebbi betöltők elutasíthatják a csúcsos zárójeleket tartalmazó típusneveket.

## M4.8 · Generikus variánsok

A felhasználói variáns a meglévő 0-s fajtajelzővel kerül a típustáblába. A teljes név például Loading.State<Size<I32>>. A betöltő a névben hivatkozott típusokat a korábbi bejegyzések között keresi. Az ágak és mezők deklarációs sorrendben szerepelnek. A Copy tulajdonságot a betöltő minden ág mezőiből újraszámolja. A beépített Option és Result saját ellenőrzése megmarad. A fájlformátum verziója változatlan. Az új neveket az M4.7 és korábbi betöltők elutasíthatják.

## M4.11 · ByteView

Az SLB4 típustáblában a 4-es fajtajelző kizárólag a ByteView névhez tartozik, az ágak száma nulla. A puffer címe és a futásidejű nézet nem kerül a fájlba. A type indexek és a kódolt utasítások formátuma változatlan. Az új típust és utasításokat a korábbi betöltők elutasíthatják.

| Kód | Művelet | Verem bemenete az első argumentumtól | Kimenet |
|---|---|---|---|
| 41 | VIEW_OPEN | U64, U64, Bytes | Option<ByteView> |
| 42 | VIEW_SUB | U64, U64, ByteView | Option<ByteView> |
| 43 | VIEW_AT | U64, ByteView | Option<U64> |
| 44 | VIEW_U32LE | U64, ByteView | Option<U64> |
| 45 | VIEW_U32BE | U64, ByteView | Option<U64> |

Az utasítás argumentuma a kimeneti típus indexe. Az ellenőrző megkülönbözteti a Bytes és ByteView operandusokat. A nézetet a mintakötés UNPACK utasítása vagy egy paraméter teszi elérhetővé. A MOVE és STORE nézethelyen érvénytelen. A VLEN nézeten a logikai tartomány hosszát adja. Az egyenlőség a nézett bájtokat hasonlítja össze.

A forrásbeli kölcsönzést a fordító ellenőrzi. A VM a gyökérpuffert referenciaszámlálással védi, így a nézet érvényessége a forrásellenőrző újrafuttatása nélkül is biztosított. Minden határellenőrzés a szülő logikai hosszához viszonyít. Csak sikeres ellenőrzés után számítjuk az abszolút eltolást.

## M4.13 · READ_RANGE

Az SLB4 46-os utasítása három értéket vár a veremben, alulról felfelé Text útvonalat, U64 eltolást és U64 bájtszámot. Az utasítás argumentuma a Result<Bytes,IoError> típusindexe. A művelet a három értéket egyetlen eredménnyel helyettesíti. A szükséges hatás az fs.read, maszkja 2. Az ellenőrző megvizsgálja a modult, a hatást, a bemeneteket és az eredmény szerkezetét. A futtató a könyvtárengedélyt is megköveteli.

A READ_ALL kódja továbbra is 32. A 0.4.12 betölti a korábbi SLB4 modulokat. A fordító a beépített std.fs modul mindkét eljárását beilleszti, ezért egy újrafordított, csak ReadAll hívást tartalmazó programhoz is szükséges lehet a 0.4.12-es futtató.

### M11.0 · Könyvtárlista

A 46-os utasításnál az eredménytípus választja ki a verem aláírását. Mindhárom változat egyetlen eredményt hagy a veremben, és `fs.read` hatást, valamint futáskor olvasási engedélyt igényel.

| Eljárás | Bemenetek alulról felfelé | Eredmény |
|---|---|---|
| `ReadRange` | `Text U64 U64` | `Result<Bytes,IoError>` |
| `ListDir` | `Text` | `Result<List<Text>,IoError>` |
| `NameAt` | `U64 List<Text>` | `Result<Text,IoError>` |

A `ListDir` a megnyitott gyökérhez képest oldja fel az útvonalat. A `.` csak ennél a műveletnél jelöli magát a gyökeret. A nem rekurzív lista a közönséges fájlok neveit tartalmazza UTF-8 bájtsorrendben. A `NameAt` a kölcsönzött listából a megadott, nullától induló indexhez tartozó szöveget adja vissza. A hibás index eredménye `Err`. Az új aláírásokhoz M11.0-s vagy újabb VM szükséges.

## M4.14 · Megnyitott fájlok

Az SLB4 5-ös fajtajelzője a FileReader beépített típust jelöli, ágak nélkül. A bájtkód csak a típust tárolja. A fájlleíró és az ellenőrzött méret és időbélyeg az Open végrehajtásakor keletkezik. A régebbi modulok formátuma változatlan, az új utasítások legalább 0.4.13-as futtatót igényelnek.

| Kód | Utasítás | Verem bemenete | Kimenet |
|---|---|---|---|
| 47 | FILE_OPEN | Text | Result<FileReader,IoError> |
| 48 | FILE_SIZE | FileReader | Result<U64,IoError> |
| 49 | FILE_READ_AT | U64, U64, FileReader | Result<Bytes,IoError> |

Az argumentum a kimeneti típus indexe. A betöltő ellenőrzi a bemeneti típusokat, az eredmény szerkezetét, az SLB4 verziót és az fs.read hatást. A futtató külön ellenőrzi az olvasási jogosultságot.

## M11.4 · Gazda-API 1.0.0

A [verziózott művelettábla](../api/v1.json) a fordítási és ellenőrzési szerződést rögzíti. A verzióigény a gazda indítási feltétele. Nem kerül új mező a modulba. Az SLB1–SLB4 fejléc, az utasítások számozása és az ellenőrzőösszeg változatlan.

A név szerint azonosított SLB4-adapter paraméterei, eredménytípusa és hatásmaszkja pontosan egyeznek a táblával. Az adapterben a paraméterek sorrendjében az első `moves` helyet MOVE, a többit LOAD tölti be. Ezután a megadott utasítás következik az eredménytípus indexével, majd RET. Az `inputs` a forrásnyelvi in lista hossza, a `moves` a kiadott MOVE utasítások száma. A két érték eltérhet. A 31-es utasítás skaláris formája kizárólag az ismert grafikai, beviteli és hangadapterekben érvényes. A szerkezeti, verem-, típus- és hatásellenőrzések továbbra is kötelezők.

Az API-igény hibája SL-V002, a hibás modulé SL-B001. A [futtatási leírás](../../docs/roadmap/M11.4.md) tartalmazza a kompatibilitás szabályait.

## M19.7 · Gazda-API 1.7.0

A std.console.resources tíz új eljárása a meglévő WRITE_TEXT adapteren
és a console.write hatásellenőrzésen keresztül érhető el. A kérés és az
aktív erőforrás külön I32 azonosítót kap. Az SLB formátuma változatlan.
A pontos aláírásokat az [API-tábla](../api/v1.json) rögzíti.

## M19.8 · Gazda-API 1.8.0

A StreamBudget, Preload, StreamStep, LoadProgress, CachedBytes és TrimCache
a std.console.resources meglévő WRITE_TEXT adapterét használja a console.write
hatással. Az SLB formátuma változatlan. Az [API-tábla](../api/v1.json) tartalmazza
az aláírásokat, a [betöltési leírás](../../docs/roadmap/M19.8.md) az életciklust.

## M19.12 · Gazda-API 1.9.0

A std.console.physics kilenc eljárása a WRITE_TEXT adaptert és a console.write
hatást használja. Az SLB formátuma változatlan. Az [API-tábla](../api/v1.json)
tartalmazza az aláírásokat, a [fizikai modul leírása](../../docs/roadmap/M19.12.md)
a listák mezősorrendjét és az eredmények élettartamát.

## M19.13 · Gazda-API 1.10.0

A std.console.navigation 12 műveletét a WRITE_TEXT adapter kezeli console.write engedéllyel. A térképek és kötegek azonosítói csak az adott VM-ben érvényesek. Az SLB formátuma változatlan.

## M19.14 · Gazda-API 1.11.0

A std.console.motion Step, Track, Burst, Spark és Clear műveletét a WRITE_TEXT adapter kezeli console.write engedéllyel. A köteg eredményei a VM-ben maradnak. Az SLB4 formátuma változatlan.
