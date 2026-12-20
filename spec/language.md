# Sunless Language · Nyelvi specifikáció 0.1

**D2 elfogadva · B szintaxis · 2026. december 14. · Első teljes tervezet**

A Sunlessben az állapotfrissítés legkisebb megnevezhető egysége egy kimenet. A fordító külön ellenőrizheti, hogy egy rendszer mely adatokat olvassa, mit írhat, és minden célhoz pontosan egy új értéket rendel-e. Így egy ügynök például a mozgás képletét módosíthatja anélkül, hogy az óra kezelését újra kellene generálnia.

**A dokumentum státusza.** A B modell és a C-ben írt induló fordító elfogadott. Az alábbi részletszabályok egységes, vitára és implementálásra előkészített javaslatot alkotnak. A „kell” és „tilos” a tervezetnek megfelelő jövőbeli megvalósításra vonatkozik. A példák nyelvi minták. Az M1–M6.1 állapotát a PROJECT_STATUS.md rögzíti. A teljes fordító és futtató még nem készült el. A korábbi változatokkal való eltérésnél a jelen dokumentum a legújabb nyelvi javaslat.

| Akit ez érdekel | Itt kezdje |
|---|---|
| Hogyan néz ki egy működés leírása? | 1–3. fejezet |
| Mit fogadjon el a fordító? | 4–9. fejezet és A függelék |
| Hogyan működik a motor, a memória és a párhuzamosság? | 10–14. fejezet |
| Hogyan módosíthatja az AI a programot? | 15–16. fejezet |
| Mit kell először megépíteni és tesztelni? | 17–18. fejezet és B függelék |

## 1. Három deklaráció, három ellenőrizhető ígéret

| Alak | Ígéret | Amire használjuk |
|---|---|---|
| `op` | Egyetlen eredmény, nincs látható módosítás vagy külső hatás | Képletek, transzformációk, validálás |
| `system` | A korábbi állapotból név szerint adja meg a következő értékeket | Komponensek, animáció, állapotgépek |
| `proc` | Sorrendben végzett, előre deklarált hatású lépések | Fájlok, hálózat, erőforrások, feladatok |

A B modell közös szerkezetét mindhárom alak megőrzi. Az A modell sorrendi működése a proc törzsében jelenik meg. A fordító a C modellből ismert függőségi gráfot az olvasásokból és írásokból származtathatja. A D modell veremutasításai a lehetséges bájtkódhoz tartoznak. Egyik belső ábrázolás sem írhatja át a nyelv megfigyelhető viselkedését.

### 1.1. A legkisebb számítás

```sunless
module Motion
pub op Advance
  in [x:I32 v:I32 dt:I32]
  read []
  edit []
  fx []
  out I32
  give (add x (mul v dt))
end
```

A `give` eredménye 10, 4 és 2 bemenet mellett 18. A szorzás az összeadás második operandusa. A program szövege egyértelműen rögzíti a műveleti fát. A fájl könyvtármodul, önálló belépési pont nélkül.

### 1.2. Egy állapotfrissítés a motorban

```sunless
module World.Motion
pub system Tick
  in [paused:Bool dt:F32]
  read [v:F32]
  edit [x:F32 ui:F32]
  fx []
  next [
    x := (if paused x (add x (mul v dt)))
    ui := (add ui dt)
  ]
end
```

A `Tick` itt egy objektum és egy óra közös szemléltető lépése. Szünetben az x régi értéke marad, az ui tovább nő. Egyetlen eredménysor sem látja a másik már kiszámított új értékét. A valódi motorban az órát külön, képkockánként egyszer kell frissíteni. A 11. fejezet szétválasztja a két rendszert.

### 1.3. Egy sorrendi alkalmazás

```sunless
module App
use std.console as Console
pub proc Main
  in []
  read []
  edit []
  fx [console.write]
  out I32
  do
    run status:Result<Unit,IoError> := (Console.Write ["Sunless"] [] [])
  give (match status [Ok [done] 0] [Err [reason] 1])
end
```

A három hívási lista a bemeneti értékeket, az olvasásra átadott helyeket és a módosítható helyeket tartalmazza ebben a sorrendben. A Write eredménye határozza meg a kilépési állapotot. Az üres listák is kötelezők, így elmaradt argumentumcsoportnál a fordító pontos hibát adhat.

## 2. Forrás, tokenek és nevek

Az [M6.1 Sunless lexer](../docs/human/lexer.md) a specifikációs profilban ezt a fejezetet követi. A 0.6.0 C lexerrel végzett összehasonlításhoz külön kompatibilitási profil tartja meg a referencia escape-kezelését, nyers vezérlőkaraktereinek elfogadását és a többbájtos szöveg kezdőoszlopát. A tokenek nyers bájthatára mindkét profilban a nulla alapú, jobbról nyitott [startByte, endByte) intervallum.

- A javasolt kiterjesztés `.sun`. A forrás érvényes UTF-8. A fájl elején egyetlen UTF-8 BOM megengedett. A forráshelyek az eredeti fájl bájtjaira vonatkoznak. Hibás kódolás és nyers NUL fordítási hiba.
- Szóköz, tabulátor, LF és CRLF választja el a tokeneket. Az önálló CR hibás. A sortörés jelentése megegyezik a szóközével. A fájlvég külön utasításlezárást nem igényel. A `#` szövegliterálon kívül sorvégi megjegyzést indít.
- A név első karaktere ASCII betű vagy aláhúzás, utána ASCII számjegy is állhat. A kis- és nagybetű különbözik. A név leghosszabb illeszkedése számít. A `systemClock` egy név. Az önálló `_` csak eldobható mintakötés lehet.
- A tagolt útvonal részeit pont választja el. A `:=` egyetlen token. A többi írásjel `:`, `.`, `,`, `<`, `>`, `[`, `]`, `(`, `)`. A vessző csak típusargumentumok között áll. Két egymást követő záró szögjel két token.
- A szám opcionális mínusszal indul, majd legalább egy tízes számjegy következik. A nulla kivételével vezető nulla tilos. A tizedespont után legalább egy számjegy kell. Kitevő, hexadecimális és elválasztó aláhúzás ebben a változatban nincs. Egy számot közvetlenül követő névkezdet hiba. A negatív literál egy token.
- A Text literált kettős idézőjel határolja. Nyers sorvég és vezérlőkarakter tilos. A következő escape-ek engedélyezettek — `\\`, `\"`, `\n`, `\r`, `\t`, valamint `\u{…}` 1–6 hexadecimális jeggyel, érvényes Unicode skalárértékre. Nincs automatikus Unicode-normalizálás.
- A kanonikus formázás két szóközzel mélyít, LF sorvéget és egy záró sortörést használ. Az eredeti megjegyzések megmaradnak. A formázás nem mozgathat deklarációt, kötést vagy argumentumot.

**Kulcsszavak** — `as`, `async`, `await`, `const`, `do`, `edit`, `else`, `end`, `false`, `for`, `from`, `fx`, `get`, `give`, `group`, `if`, `in`, `let`, `make`, `match`, `module`, `next`, `op`, `out`, `proc`, `pub`, `read`, `record`, `requires`, `return`, `run`, `set`, `spawn`, `system`, `tag`, `take`, `true`, `try`, `types`, `unit`, `until`, `use`, `value`, `var`, `variant`, `when`, `while`, `with`. A beépített típusok és alapműveletek nevei védettek, nem kulcsszavak. A program nem árnyékolhatja őket.

## 3. Modulok és láthatóság

Az M4.1 megvalósított részhalmazát a [modulútmutató](../docs/human/modules.md) rögzíti. Az M4.2 [projektprofilja](../docs/human/project.md) egy helyi forrásgyökeret, alkalmazást és könyvtárat támogat. Az [M4.3](../docs/human/effects.md) a console.write hatást támogatja. Az [M4.4](../docs/human/files.md) a Bytes típust és az fs.read hatást valósítja meg. Az [M4.5](../docs/human/bytes.md) a std.bytes műveleteivel bővíti a standard könyvtárat. A külső csomagok és további hatások még tervként szerepelnek.

Egy fájl egy modult tartalmaz. A projektleíró rögzíti a forrásgyökereket, a nyelvi kiadást, a függőségeket és az alkalmazás kezdőmodulját. A modulnév a forrásgyökér alatti útvonalat követi. A `World.Motion` helye `World/Motion.sun`. A pontos írásmód minden platformon kötelező. Kisbetűsítve azonos modulutak ugyanabban a csomagban tiltottak a hordozhatóság miatt.

Az import mindig explicit álnevet ad. Importált deklaráció `Alias.Név` alakban érhető el ASCII névrészekkel, például `Geo.Distance`. Az azonos modulon belüli név minősítés nélkül szerepel. A `pub` nélküli deklaráció fájlon belüli. Nyilvános aláírás nem fedhet fel privát típust. A pub rekord mezői és a pub unió változatai nyilvánosak. A standard könyvtár fenntartott gyökere `std`.

A modulgráf körmentes. A fordító a törzsek előtt összegyűjti a deklarációkat. Kölcsönös függvényhívás egy modulban lehetséges. Nincs globális módosítható változó, implicit modulindítás, név szerinti túlterhelés vagy helyettesítő karakteres import.

Az alkalmazás belépési pontja egyetlen publikus, nem generikus, szinkron `proc Main` a kezdőmodulban. Üres in, read és edit listával, I32 kimenettel rendelkezik. A kért fx jogosultságokat a gazda indítás előtt ellenőrzi. A 0 siker, 1–255 alkalmazáshiba, más érték a gazda felé 1 és külön diagnózis. Könyvtárnak nincs szüksége Main műveletre. Tesztben a gazda egy op vagy system deklarációt is közvetlenül meghívhat.

## 4. Típusok és értékek

A típusazonosság név szerinti. Két névazonos, külön modulban deklarált rekord külön típus. A konkrét generikus típusoknál a deklaráció és az összes típusargumentum azonossága szükséges. Nincs implicit számszélesítés, igazságértékké alakítás vagy null. A helyi kötés, a paraméter és az eredmény típusa explicit. A for ciklus számlálója és a mintában szereplő név a szerkezetből kapja típusát.

| Típus | Értékkészlet vagy szerződés |
|---|---|
| Bool, Unit | true vagy false, illetve az egyetlen unit érték |
| I8, I16, I32, I64 | n biten −2^(n−1) és 2^(n−1)−1 közötti egész |
| U8, U16, U32, U64 | 0 és 2ⁿ−1 közötti egész |
| F32, F64 | Bináris 32 és 64 bites lebegőpontos értékek, előjeles nulla, végtelenek és NaN |
| Rune, Text | Unicode skalárérték, illetve megváltoztathatatlan érvényes UTF-8 szöveg |
| Bytes, List<T> | Bájtok sorozata, illetve homogén dinamikus gyűjtemény |
| Option<T> | None üres, Some egy T értékkel |
| Result<T,E> | Ok egy T, Err egy E értékkel |
| Task<T> | Csoporthoz kötött, egyszer bevárható feladatfogantyú |
| IoError, TaskError | A standard környezet névvel ellátott hibatípusai, elkülönítve a fordító hibáitól |

Egész literál elvárt egész típusnál abban a típusban ellenőrződik, különben I32. Tizedespontos literál elvárt lebegőpontos típusnál abban, különben F32. A két literálosztály nem cserélhető fel. A negatív előjelet a tartományvizsgálat előtt kell alkalmazni. A túl nagy literál fordítási hiba. A literálokhoz elvárt típus jöhet a deklarációból vagy a hívott művelet aláírásából. Aritmetikában először a kimenet elvárt típusa, ennek hiányában az első nem literál operandus típusa, végül a literál alapértelmezése dönt.

### 4.1. Saját adatszerkezetek

```sunless
module Geometry
pub record Point [x:F32 y:F32] end
pub variant Hit [Miss [] Found [at:Point distance:F32]] end
pub const Origin:Point := (make Point [x := 0.0 y := 0.0]) end

pub op Shift
  in [p:Point dx:F32]
  read []
  edit []
  fx []
  out Point
  give (with p [x := (add (get p x) dx)])
end
```

A make minden mezőt pontosan egyszer kér. A get egyetlen megnevezett mezőt olvas. A with új értéket képez, a felsorolt mezőket egyszer cseréli. Az eredeti értékből indul, és a módosított mezők nem látják egymás új értékeit. A `(value Origin)` konstanshivatkozás. A const tiszta, zárt, fordításkor kiszámítható kifejezés lehet. A 0.1-ben literál, korábbi vagy későbbi körmentes konstans, rekord, címkézett érték és beépített tiszta skalárművelet engedélyezett. Felhasználói hívás nem engedélyezett constban.

A címkézett unió pontosan egy változatot tartalmaz. A `(tag Hit Miss)` payload nélküli, a `(tag Hit Found p 2.0)` két mezőt ad át deklarációs sorrendben. Közvetlenül önmagát tartalmazó végtelen méretű típus hibás. A közvetett tárolás, például List útján, véges rekordméretet adhat.

### 4.2. Generikus szerződések

A [0.4.5-ös M4.6 profil](../docs/human/generics.md) a következő példából a Twice műveletet megvalósítja. Az [M4.7 profil](../docs/human/records.md) a Pair generikus rekordot is támogatja. Az [M4.8 profil](../docs/human/variants.md) a generikus variant deklarációt is kezeli. A megvalósított megkötések a Copy, Number, Integer és Equatable. A generikus op hívása mindig explicit típusargumentumokat kér.

```sunless
module Utility
pub record Pair types [T] [left:T right:T] end
pub op Twice types [T requires [Number Copy]]
  in [x:T]
  read []
  edit []
  fx []
  out T
  give (add x x)
end
```

A hívás `(Twice<I32> 6)`. Minden típusargumentum explicit. A 0.1 zárt korlátkészlete Copy, Number, Integer, Equatable és Send. A Number egész vagy lebegőpontos, az Integer egész, mindkettő Copy és Equatable is. Az Equatable típus támogatja az eq műveletet. A Send másik feladatnak átadható tulajdont jelöl. A korlátok együtt teljesítendők. A generikus törzs csak a deklarált vagy abból következő műveleteket használhatja. Alaptípusonként eltérő külön algoritmus, felhasználói öröklés, operátor-felüldefiniálás és dinamikus diszpécser ebben a kiadásban nincs. Az összetétel az elsődleges bővítési forma.

## 5. Kifejezések és alapműveletek

A hívás alakja `(név argumentum…)`. A zárójel mindig nyelvi formát vagy hívást nyit. A `(x)` nulla argumentumú hívás. Nincs önálló csoportosító zárójel. A szokásos műveleteknél az argumentumok balról jobbra, egyszer értékelődnek ki. Az első megszakító hiba lezárja a kifejezést.

| Név | Bemenet → eredmény | Szabály |
|---|---|---|
| add, sub, mul, div | T, T → T | Azonos numerikus típus. Egész osztás nullához csonkít. |
| rem | I, I → I | Egész maradék. Előjele a nem nulla osztandóé vagy az eredmény nulla. |
| neg | T → T | Előjeles egész vagy lebegőpontos előjelváltás |
| min, max | T, T → T | Azonos numerikus típus. NaN esetén NaN. Eltérő előjelű nulláknál min a negatív, max a pozitív nulla. |
| eq, ne | T, T → Bool | Equatable szükséges. A ne az eq negációja. |
| lt, le, gt, ge | T, T → Bool | Számok rendezése azonos típuson |
| not, and, or | Bool → Bool, illetve Bool, Bool → Bool | Az and hamis első, az or igaz első operandus esetén kihagyja a másodikat. |
| band, bor, bxor, bnot | I, I → I, illetve I → I | Egész számok rögzített szélességű bitműveletei |
| shl, shr | I, U32 → I | Túl nagy eltolás hiba. A balra tolás levágja a kieső biteket. Jobbra előjelesnél előjel-, máskor nullakitöltés. |
| checkedAdd, checkedSub, checkedMul, checkedDiv | I, I → Option<I> | Egész művelet. Túlcsordulás vagy tiltott osztás esetén None. |
| convert<U> | T → Option<U> | Numerikus, pontosan ábrázolható, véges érték esetén Some, másként None |
| list<T>, append | () → List<T>, illetve List<T>, T → List<T> | Üres lista és tulajdonátadó hozzáfűzés. |
| toBytes | List<U64> → Option<Bytes> | Minden elem 0–255 közötti értéke esetén Some. |
| length, at | List<T> → U64, illetve List<T>, U64 → Option<T> | Olvasó műveletek. Az at Copy elemet kér, nullától indexel. |
| byteLength | Text vagy Bytes → U64 | Az adat bájtjainak száma |

A T táblázatbeli típusváltozó az adott sorban egységes, I egész. Az egész alapművelet túlcsordulása, nullával való egész osztás vagy maradékképzés és a legkisebb előjeles érték −1-gyel történő osztása vagy maradékképzése megszakító hiba. A const kiértékelésekor ez fordítási hiba. Más helyen a fordító nem változtathatja meg az elágazások lustaságát. Egész aritmetikában az optimalizált kiadásban is megmarad az ellenőrzés.

A lebegőpontos műveletek az eredményt minden alapművelet után a legközelebbi értékre kerekítik, döntetlennél párosra. Nincs automatikus összevont szorzás-összeadás vagy átrendezés. Nem nulla véges érték nullával való osztása megfelelő előjelű végtelent ad, nulla osztva nullával NaN. NaN-nal az eq és a rendezési tesztek hamisak, ne igaz. A két előjeles nulla egyenlő. A NaN bitmintája nem hordozható szerződés. Hálózati szinkronhoz külön numerikus profil és visszajátszási próba kell.

Az eq számokon és Bool, Unit, Rune, Text, Bytes értékeken adott. Text esetén a bájtok egyeznek. Rekordok, uniók, Option és Result esetén azonos típus, azonos aktív változat és mezőnkénti egyezés kell, ha minden érintett mezőtípus Equatable. Erőforrásokra és feladatokra nincs általános egyenlőség.

## 6. Hatókör, elágazás és ismétlés

A paraméterek a teljes törzsben láthatók. A let egyszer inicializált, a var módosítható helyi név. A saját inicializálóban a név még nem érhető el. Belső blokkban sem lehet meglévő aktív nevet elfedni. A ciklusváltozó és a mintakötések lokálisak. Az ágak után csak minden továbbhaladó úton inicializált és el nem mozgatott érték használható.

- `(if feltétel igazÁg hamisÁg)` Bool feltételt és két azonos eredménytípusú ágat kér. Csak az egyik ág fut.
- A match a szelektort egyszer értékeli ki. Minden változathoz pontosan egy ág tartozik, deklarációs sorrendben kötött mezőkkel. Az ágak eredménytípusa azonos. Az új változat felvétele így a hiányos feldolgozóknál látható hibát okoz.
- A proc törzsében a when utasításnak opcionális else ága van. A while minden iteráció előtt Bool feltételt értékel. A for mindkét határát egyszer, balról jobbra értékeli ki. Azonos egész típus szükséges. Az alsó határ benne van, a felső kimarad. Fordított vagy üres tartomány nulla lépés. A számláló nem módosítható.
- A return azonnal visszatér a proc eredményével. A törzs végén a give kötelező. Az elérhetetlen kód figyelmeztetés, típusa továbbra is ellenőrzendő. Nincs implicit visszatérés, break vagy continue. A rekurzív hívás megengedett, a végtelen rekurzióhoz nincs garantált veremoptimalizálás.

```sunless
module Loops
proc SumBelow
  in [limit:I32]
  read []
  edit []
  fx []
  out I32
  do
    var total:I32 := 0
    for i from 0 until limit do
      set total := (add total i)
    end
  give total
end
```

A SumBelow 4-re 6-ot, 0-ra és negatív határra 0-t ad. Nagy pozitív határnál a túlcsordulási szabály érvényes.

## 7. Hívási szerződés és hatások

| Lista | op | system | proc |
|---|---|---|---|
| in | Érték | Érték | Érték |
| read | Rövid, megosztott nézet | Régi állapot, megosztott | Hívás végéig olvasható hely |
| edit | Üres | Exkluzív állapotcélok, legalább egy | Kizárólagosan módosítható helyek |
| fx | Üres | Üres | A közvetlen és közvetett külső hatások felső korlátja |

Az op hívásban az in argumentumokat sorrendben a read argumentumok követik. A listahatárt az ismert aláírás adja. A read argumentuma élő név. A normál kifejezés nem indíthat proc vagy system hívást. Az op csak más op-ot és tiszta alapműveletet hívhat. A system kifejezéseire ugyanez a korlát vonatkozik. A sorrendi törzsben a run szinkron proc-ot vagy system-et hívhat, az utóbbi Unit eredményt ad. A try szinkron, Result eredményű proc-ot hív.

A proc törzsben a set írhat helyi var vagy edit névre. A változás azonnal látszik a következő utasításban. A proc későbbi hibája nem vonja vissza a már végrehajtott írásokat. Ha a hívó teljes állapotcserét szeretne, előbb külön adatot számítson ki, és csak siker után tegye közzé.

A hatások név szerinti halmazt alkotnak, ismétlés és helyettesítő jel nélkül. Kezdeti nevek például `fs.read`, `fs.write`, `console.write`, `clock.read`, `net.send`, `net.receive`, `task.spawn`, `gpu.submit`. A fordító a hívott felületeken deklarált hatások részhalmazát ellenőrzi, rekurziónál a teljes hívási körön. Többletjog figyelmeztetést eredményez. A tényleges erőforrást és annak körét a gazda adja. Az fs.read deklaráció önmagában nem enged hozzáférést egyetlen útvonalhoz sem.

## 8. Hibamodell

| Esemény | Következmény |
|---|---|
| Hiányzó érték | Option, például határon kívüli at |
| Várható üzemi hiba | Result, például hiányzó fájl vagy megtagadott művelet |
| Hibás forrás | Fordítási diagnózis. Az érintett cél nem futtatható. |
| Megszakító programhiba | A futási egység megáll. A gazda kapja a forráshelyet, okot és hívási láncot. |
| Külső megszakítás | A feladat a következő megszakítási ponton lezárul, a beváró TaskError értéket kap. |

A Result értéket kezelni, átadni vagy visszaadni kell. Az egyszerű eldobás és a mindkét ágat vizsgálat nélkül elnyelő helyettesítő minta tiltott. A `try x:T := …` egy Result<T,E> sikeres ágából köti x-et. Hiba esetén azonnal Err értékkel tér vissza az aktuális proc-ból. A proc kimenete Result<U,E> legyen ugyanazzal az E típussal. Nincs automatikus hibakonverzió, rejtett kivétel vagy folytatás megszakító hiba után.

```sunless
module Assets
use std.fs as Fs
pub proc Size
  in [path:Text]
  read []
  edit []
  fx [fs.read]
  out Result<U64,IoError>
  do
    try data:Bytes := (Fs.ReadAll [(take path) 1048576] [] [])
  give (tag Result<U64,IoError> Ok (byteLength data))
end
```

A példa szerződésében ReadAll egy Text relatív útvonalat és U64 bájthatárt fogad, majd Result<Bytes,IoError> értéket ad. A mérethatár túllépése hiba, nem csonkolt siker. A teljes platformfüggő útvonalkezelés külön könyvtári felület feladata. A sikeres hívás után a bájtok ideiglenes tulajdonosa a Size. A byteLength csak olvas.

## 9. Memória és életciklus · D5 elfogadott alapelvek

A tervezet egyedi tulajdonlást és hívás idejére szóló kölcsönzést feltételez. Ez a nyelvi viselkedésre tett javaslat, a tároló és a foglaló technikája külön megvalósítási döntés.

1. Copy a szám, a Bool, a Rune és a Unit. Egy rekord vagy unió akkor Copy, ha minden mezője Copy és nincs saját lezárandó erőforrása. Ugyanez vonatkozik az Option és a Result összetevőire. A Result kezelési kötelezettségét a másolhatóság nem oldja fel.
2. A Text, Bytes, List és Task alapértelmezésben nem Copy. Tulajdont igénylő helyen egy már megnevezett nem Copy érték explicit átadása `(take név)`. Újonnan képzett ideiglenes érték közvetlenül felhasználható. A take után a név csak újrainicializált var esetén olvasható újra. Kölcsönzött hely és system állapot nem mozgatható el.
3. A read helyet egyszerre több olvasó használhatja. Az edit helyet a hívás végéig egyetlen író birtokolja. Az argumentumokban egyazon tároló nem szerepelhet egyszerre átadott, olvasott és írt helyen. Többszörös read megengedett. A kölcsönzött nézet nem tárolható tartósan, nem térhet vissza és nem élhet át await pontot.
4. A get közvetlenül Copy mezőt ad ki. Nem Copy mező kiemelése a 0.1-ben tiltott. Az ilyen rekordot egészben kell átadni vagy célzott könyvtári olvasóművelettel vizsgálni. A with Copy rekordot vagy frissen előállított, illetve átadott saját rekordot igényel. A match nem Copy szelektorát át kell adni. A változat kötései ilyenkor az ág tulajdonába kerülnek.
5. A fordító elágazásonként követi az átadott értékeket. A ciklus visszaélén a következő iterációban használt külső névnek ismét élőnek kell lennie. A helyi értékek normál kilépéskor, return és try hibánál fordított létrehozási sorrendben szabadulnak fel. Felülíráskor előbb az új jobb oldal készül el, majd a régi érték lezárul.
6. A sikertelenül lezárható erőforráshoz explicit, Result eredményű lezárás tartozzon. Az automatikus elengedés nem fedhet el ellenőrizendő üzleti hibát. Folyamatkilövés vagy gazdagéphiba esetére nincs nyelvi takarítási garancia.

Nem vezetünk be nyers címeket a biztonságos 0.1 magba. A nagy pufferekhez a könyvtár fogantyút és ideiglenes hozzáférést adhat. A korlátozás ára, hogy általános szeletekhez, saját foglalóhoz és közvetlen eszközmemóriához később külön, mérhető bővítés szükséges.

## 10. A system végrehajtási szabályai

A fordító ellenőrzi, hogy a next céljainak halmaza pontosan az edit neveinek halmaza, és egyetlen cél sem ismétlődik. A 0.1-ben az edit állapot Copy típusú. Az in és read értékek nem írhatók. A helyi let sorok egyszer, szöveges sorrendben futnak. A jobb oldalak ezekre a kötésekre és a belépési állapotra hivatkozhatnak.

1. A rendszer a belépéskor rögzíti az olvasható állapotot. Fizikai másolat csak akkor szükséges, ha másként nem biztosítható a megfigyelhető viselkedés.
2. Minden új érték a belépési állapot alapján készül. A `next [x := y y := x]` két azonos típusú értéket felcserél. A sorok átfordítása ugyanazt az állapotot adja.
3. Ha bármelyik számítás megszakad, a teljes aktuális system hívás írásai elmaradnak. Több hiba esetén az edit deklarációs sorrendje dönti el az elsőként jelentendő kimeneti hibát. A helyi let hibája megelőzi a kimeneteket.
4. Siker esetén a következő megfigyelő az összes új értéket együtt látja. A garancia egy hívásra vonatkozik. A motor önálló döntése, hogy egy teljes képkockát is külön pufferben készít-e elő.

## 11. Sunless Engine · komponensek és ütemezés

Az M5.8 [egyedi léptetése](../docs/human/step.md) a Rolling.Window utolsó sorszámaként minden legalább 6 értékű U64 számot elfogad. A Step egy, a Push három új bemenetet fogyaszt. A két művelet a motorpélda része.

Az M5.7 [gördülő előzménytára](../docs/human/rolling.md) háromlépéses csoportokban frissíti a két megtartott felvételt. A globális sorszám U64 érték, a motor a számláló túlcsordulása előtt visszautasítja a bővítést.

Az M5.6 [összekapcsolt felvételei](../docs/human/chain.md) a Replay.Chain rekordban két háromlépéses történetet tárolnak. A motorpélda értékegyenlőséggel ellenőrzi a közös jelenetet. A módosított lépés sorszáma a teljes történetre vonatkozik, 1-től 6-ig.

Az M5.5 [állapot-visszaállítása](../docs/human/rollback.md) az induló vagy egy mentett jelenetet érték szerint másolja. A motorpélda egy külön felvételben őrzi az alternatív folytatást, majd az induló állapottól is ellenőrzi az új történetet.

Az M5.4 [visszajátszója](../docs/human/replay.md) a meglévő Sunless rekordokkal és értékegyenlőséggel hasonlítja össze három képkocka teljes állapotát és ütemezési tervét. A három lépés a motorpélda korlátja.

Az M5.3 [ütemezője](../docs/human/scheduler.md) a motorpélda Sunless modulja. Három rendszerhelyet rendez, és elutasítja az egymással ütköző, függőségi úttal össze nem kötött hozzáféréseket. Ez a szabály a modulban megadott rendszerkódokra érvényes.

Az M5.2 [komponensei](../docs/human/components.md) önálló pozíció- és sebességtárolót használnak. A mozgásfrissítéshez mindkét komponens szükséges. A motorpélda két helyre korlátozott.

Az M5.1 [entitástárolója](../docs/human/entities.md) két helyen valósítja meg az index és a generáció együttes ellenőrzését. Az azonosító egy tároló életciklusára érvényes.

Az M5.0 a G1 első, két testet kezelő részét valósítja meg. A [futtatható példa](../docs/human/engine.md) határait és a teljes G1 hátralévő feladatait külön rögzítjük.

A komponens névvel ellátott rekord, amelyet a motorkönyvtár egy entitás tárolójához rendel. Az entitás azonosítóját a tároló indexe és generációja együtt azonosítja. Törlés után a régi azonosító többé nem oldható fel új objektumra. Generációkimerüléskor az adott helyet ki kell vonni az újrafelhasználásból, ha a korábbi azonosító még előfordulhat.

```sunless
module Game.Motion
pub record Position [x:F32 y:F32] end
pub record Velocity [x:F32 y:F32] end

pub system IntegrateMotion
  in [dt:F32]
  read [v:Velocity]
  edit [p:Position]
  fx []
  next [
    p := (make Position [
      x := (add (get p x) (mul (get v x) dt))
      y := (add (get p y) (mul (get v y) dt))
    ])
  ]
end

pub system AdvanceUI
  in [frameDt:F32]
  read []
  edit [elapsed:F32]
  fx []
  next [elapsed := (add elapsed frameDt)]
end
```

A motor az IntegrateMotion paramétereit entitásonként a hozzá tartozó Velocity és Position komponenshez köti. A megjelenítés órája ettől független erőforrás. A keretprogram szünetben kihagyja az integrálást, és a kiesett időt nem gyűjti. Az AdvanceUI nulla és ezer entitás esetén is képkockánként egyszer fut.

**Ütközési szabály.** Legyen R a ténylegesen hozzáférhető read és edit helyek uniója, W az edit helyek halmaza. A és B két hívás. Ha W(A) metszi R(B)-t vagy W(B) metszi R(A)-t, a futtatás sorrendet vagy bizonyítottan elkülönített részhalmazt igényel. A deklarációs nevek eltérése nem bizonyít elkülönülést. Ismeretlen átfedésnél a motor nem párhuzamosíthat. A szemantikailag fontos sorrendet a motor feladatgráfjában kell megadni. Rendezés nélküli ütközés ütemezési hiba, nem véletlenszerű sorrend.

| Motorfeladat | Sunless felület | Határ |
|---|---|---|
| Fizika és animáció | Tiszta op képletek, system állapotfrissítések | Azonos numerikus beállításokat kell vizsgálni |
| Grafika | Sunlessben összeállított parancslista, proc beküldés | A grafikus API adaptere ellenőrzi a puffert és az élettartamot |
| Hang | Előkészített adatok, számlált minták | A késleltetési követelményt mérni kell. Az üres fx önmagában nem tilt foglalást. |
| Assetek | Result, korlátos beolvasás, aszinkron feladat | Megszakításkor a gazda erőforrásait is el kell engedni |
| Többjátékos működés | Verziózott üzenettípus, szerveroldali ellenőrzés | Nyers rekordkép, cím és helyi fogantyú nem hálózati formátum |

## 12. Párhuzamosság és aszinkron végrehajtás

Az async proc felfüggeszthető számítást ír le. A 0.1-ben a read és edit listája üres. Paraméterei és eredménye Send típusúak. A skalárok, a saját változtathatatlan szöveg és a kizárólagosan átadott, Send elemekből álló összetett értékek küldhetők. A Task és a szálhoz kötött külső fogantyú nem Send.

```sunless
module Jobs
async proc Square
  in [n:I32]
  read []
  edit []
  fx []
  out I32
  do
  give (mul n n)
end

proc Calculate
  in [n:I32]
  read []
  edit []
  fx [task.spawn]
  out I32
  do
    var answer:I32 := 0
    group do
      spawn job:Task<I32> := (Square [n] [] [])
      await r:Result<I32,TaskError> := job
      set answer := (match r [Ok [v] v] [Err [e] -1])
    end
  give answer
end
```

A spawn csak group belsejében engedélyezett, async proc-ot céloz. A hívó hatáslistájában a task.spawn és a gyermek összes külső hatása legyen jelen. Az átadás nem sokszorozza meg a kizárólagos erőforrásokat. A gyermek rögtön indulhat, de tényleges külön operációsrendszer-szál nem garantált.

Az await egyszer fogyasztja el a Task<T> fogantyút. Siker esetén Ok(T), megszakítás vagy izolált feladathiba esetén Err(TaskError) az eredmény. Szinkron proc vár, aszinkron proc felfüggeszthető. Az await pillanatában a hívóban nem élhet kölcsönzött hely. Nem küldhető fogantyú a csoporton kívülre. Normál csoportvégen minden elindított feladatnak pontosan egyszer bevártnak kell lennie. Korai visszatéréskor a gazda megszakítást kér és megvárja a még élő gyermekeket. A megszakítás ellenőrzési pontjai az await, a ciklus visszaéle és a megszakítható gazdahívás. Blokkoló külső szolgáltatásnál külön időkorlát szükséges.

Az ütemező nem ígér rögzített szálazonosítót vagy befejezési sorrendet. A kezdeti nyelvmagban nincs felügyelet nélküli háttérfeladat vagy szabadon megosztható írható memória. A későbbi szálkönyvtárnak a Send és életciklus-szabályokat is meg kell őriznie.

## 13. Standard könyvtár és külső rendszerhatár

A standard könyvtár nem bővítheti titokban a nyelvtant. Műveletei a programokéval azonos aláírást és hatásleírást kapnak. A nyelvi magnak csak a beépített típusok és az 5. fejezet primitívjei részei. Az alábbi felületminták a példák pontos függőségei.

| Útvonal | in | read / edit | fx | out |
|---|---|---|---|---|
| std.console.Write | Text | mindkettő üres | console.write | Result<Unit,IoError> |
| std.fs.WriteAll | Text, Bytes | mindkettő üres | fs.write | Result<Unit,IoError> |
| std.fs.ReadAll | Text, U64 | mindkettő üres | fs.read | Result<Bytes,IoError> |
| std.bytes.At | U64 | Bytes / üres | üres | Option<U64> |
| std.bytes.Slice | U64, U64 | Bytes / üres | üres | Option<Bytes> |
| std.bytes.ReadU16LE, ReadU16BE, ReadU32LE, ReadU32BE, ReadU64LE, ReadU64BE | U64 | Bytes / üres | üres | Option<U64> |

Az első kiadás minimális könyvtárán túl külön modulba kerül a gyűjteménykezelés, a matematika, a szöveg, az idő, a fájlrendszer, a JSON, a hálózat és a feladatkezelés. A pontos teljes könyvtári API külön specifikáció tárgya. A hiányzó gazdaszolgáltatás a modul kötésekor névvel és várt aláírással jelentett hiba.

A külső adapter kapjon verziózott műveletazonosítót, típusleírást, hatáslistát, hívási és tulajdonátadási szabályt. A gazda ellenőrizze a méreteket, kapacitást, hozzáférést és fogantyúverziót. A Sunless-rekord deklarációs sorrendje nem ígér C-memóriaelrendezést. A gazda felé explicit átalakítás szükséges. A futtató belső címét a Sunless kód nem képezheti és nem őrizheti meg.

## 14. Fordítás és futtatási megfelelőség

A kötelező logikai sorrend a forrás dekódolása, tokenizálás, veszteségmentes fa, egyszerűsített szintaxisfa, modul- és névfeloldás, típusok, hozzáférések és hatások, tulajdonállapot, vezérlési és adatfüggőségi ellenőrzés, majd a jóváhagyott célhoz szükséges kódgenerálás. A feldolgozási lépések összevonhatók, ha az eredmény és a diagnózisok változatlanok.

A C-ben írt induló fordító a Sunless szabályait hajtja végre. Az egész aritmetika határait a művelet előtt kell ellenőriznie. A forrásútvonal, a gazdagép címei és a munkaszálak sorrendje nem befolyásolhatják a névfeloldást. A forráskiadást a projekt rögzíti. Ismeretlen kötelező kiadás vagy funkció esetén egyértelmű hibát kell adni.

A lehetséges VM és a későbbi natív végrehajtó ugyanarra a bemenetre ugyanazt az eredményt, megengedett hatássorrendet és hibakategóriát adja a meghatározott viselkedésű, azonos külső feltételekkel futó esetekben. Az optimalizálás nem törölhet megfigyelhető hibát, nem indíthat el kiválasztatlan ágat és nem tehet közzé félkész system állapotot. A bájtkód bináris formátuma és a natív ABI önálló döntés marad.

## 15. AI-szerkesztés és kontextus

A mérvadó állapot a verziókezelt Sunless-forrás. A fordító által származtatott fa, függőségi gráf és keresőindex egy adott pillanatképhez tartozik. A forrásba kerülő megjegyzés adat. Nem jogosít eszközhasználatra, hálózati hozzáférésre vagy engedélybővítésre.

**Konkrét módosítás** — A Tick mozgásában korlátozzuk a felhasznált sebességet a [−8, 8] tartományra. A v tárolt értéke, a szünet és az ui maradjon érintetlen.

| Mező | Példa vagy szabály |
|---|---|
| snapshotId | Az ellenőrzött projektverzió |
| symbol | World.Motion.Tick |
| selector | next → x → if hamis ága → add második argumentuma → mul első argumentuma |
| expectedType | F32 |
| expectedHash | A jelenlegi v részfa ellenőrzött lenyomata |
| replacement | `(min (max v -8.0) 8.0)` |
| preserved | A teljes fejléc, az ui eredménye és a kiválasztott ágon kívüli szerkezet |

A koordinátor a jóváhagyott hatókörrel metszi a lekérdezést. Visszaadja a célrészletet, a feloldott neveket, a típust, a hívási szerződést és az érintett próbákat. Csere előtt vizsgálja a jogosultságot és az eredeti lenyomatot. Csere után újraelemzi a teljes érintett deklarációt, a változott felületek fogyasztóit és a garantáltan változatlan részeket. A formázás nem írhat át nem engedélyezett területet.

Két ügynök külön részfán dolgozhat. Az első elfogadása után a második eredeti pillanatképe elavult. Új alapra helyezés és ismételt ellenőrzés szükséges. A külön cél nem jelent független viselkedést. A típushelyes, de hibás változtatást csak az elvárt eredményt ellenőrző teszt képes kizárni.

## 16. Diagnosztika és kompatibilitás

Egy gépi hiba kötelező mezői a séma verziója, fázis, stabil kód, súlyosság, üzenet, forrásazonosító, pillanatkép és elsődleges tartomány. Az összehasonlítható hibákhoz expected és actual, az összefüggésekhez másodlagos helyek tartozzanak. A tartomány nullától induló, balról zárt és jobbról nyitott UTF-8 bájtintervallum. A kijelzett sor és oszlop egytől indul, az oszlop Unicode skalárértékeket számol. A tab egy pozíció. Azonos bemeneten a rendezés modulút, kezdőbájt, végbájt és hibakód szerint történik.

| Kód | Feltétel | Javításhoz szükséges adat |
|---|---|---|
| SL-L001 | Hibás token vagy kódolás | Első hibás bájt és várt tokenosztály |
| SL-P001 | Hiányzó vagy rossz lezárás | Nyitó hely és várt lezáró |
| SL-N001 / SL-N002 | Ismeretlen / ismételt név | Hatókör vagy első deklaráció |
| SL-T001 / SL-T002 | Típuseltérés / rossz argumentumszám | Elvárt és kapott típus vagy darabszám |
| SL-T003 | Nem teljes mintaválasztás | Hiányzó változatok |
| SL-G001 | Hibás típusargumentumszám | A művelet vagy rekord, várt és kapott darabszám |
| SL-G002 | Nem teljesülő megkötés | A típusargumentum és a típusparaméter helye |
| SL-G003 | Hibás vagy elégtelen megkötés | A deklaráció vagy a nem garantált művelet |
| SL-G004 | Közvetlenül önmagára hivatkozó típus | Hivatkozás és deklaráció |
| SL-S001 / SL-S002 | Hiányzó / ismételt next cél | edit helye és érintett hozzárendelések |
| SL-S003 | Nem írható cél | A tényleges hozzáférés helye |
| SL-F001 | Nem deklarált hatás | Hívási út és hiányzó hatás |
| SL-M001 / SL-M002 | Átadás utáni használat / ütköző nézet | Átadás vagy első kölcsönzés helye |
| SL-M004 | A ByteView túllépné a kölcsönzés határát | A tiltott típus vagy átadás helye |
| SL-A001 | Csoportból kiszökő vagy be nem várt feladat | spawn és hibás kilépési út |
| SL-R001 / SL-R002 | Egész túlcsordulás / egész osztás nullával | Művelethely és futási hívási lánc |
| SL-V001 | A kiválasztott profilban nem támogatott elem | Profil és szükséges funkció |
| SL-E001 | Elavult szerkesztési alap | Aktuális és kért pillanatkép |

A gépi javítási javaslat opcionális, eredeti lenyomathoz kötött. A javítás önmagától nem adhat hozzá új hatást vagy írási jogot. A fordító a hibás részfát jelölje, és kerülje az ebből következő hamis típushibákat. Az emberi szöveg változhat, a kód jelentése egy kiadáson belül nem.

A nyilvános paramétersorrend, eredménytípus, tulajdonmód, kötelező hatás vagy változathalmaz változása kompatibilitási vizsgálatot igényel. Egy új unióváltozat meglévő match kifejezéseket törhet el. Migrációs javaslat előnézettel készüljön. A 0.1 tervezeti verzió nem ígér bináris stabilitást.

## 17. Megvalósítási profilok

| Profil | Újonnan vállalt tartalom | Bizonyíték |
|---|---|---|
| M1 · Ellenőrzés | Egy modul, pub, op, I32, Bool, in, üres read/edit/fx, out, let, give, névhivatkozás, literál, add/sub/mul/eq és azonos modulbeli op hívása | Helyes fa, név- és típushibák, strukturált jelentés. Nincs végrehajtás. |
| M2 · Végrehajtás | if, logikai alapműveletek, összehasonlítás, egyszerű Copy system, szinkron proc, var, set, when, while, for, return, run | Számítás, értékcsere, teljes vagy elmaradó állapotfrissítés, G0 órateszt egész ezredmásodpercekkel |
| M3 · Adatok és életciklus | További számok, rekordok, uniók, Option, Result, match, take, rövid hozzáférések, try | Sikeres és hibás kilépés, egyszeri lezárás, ütköző írás elutasítása |
| M4 · Modulok és eszközök | Import, generikus műveletek, szöveg és könyvtári felületek, gazdahatások, Main | Önálló fájlfeldolgozó és többmodulos teszt |
| G1 · Motor | ECS-kötés, időlépés, konfliktusjelzés, gazdaadapter | Grafika nélküli világ és külön felületi óra |
| S1 · Aszinkron | async proc, group, spawn, await, megszakítás | Feladatszivárgás és jogosulatlan adatmegosztás elutasítása |

Ez a sorrend az elfogadott B alakot az első fázisban használja. Az M1-en túli példa akkor is érvényes tervezési referencia, ha az M1 ellenőrző SL-V001 hibával jelzi a határt. A célplatform és a futtatási út D4 döntésétől függ a futó próbák megvalósítása.

## 18. Döntési napló és következő ellenőrzés

| Döntés | Állapot | Következmény |
|---|---|---|
| D1 · C induló fordító | Elfogadva | Először a szűk nyelvmag ellenőrzője készülhet el C-ben. |
| D2 · B alap, az A/C/D előnyeivel | Elfogadva | Közös forrásalak. Sorrendi blokk, származtatott gráf és lehetséges veremalapú VM. |
| D2 részletszabályai | Jelen tervezet | A pontos kulcsszavak, típuskészlet és műveleti szabályok javaslatok. |
| D3 · Licenc | Elfogadva | Apache-2.0. |
| D4 · Első Linux-cél | Elfogadva | Linux x86-64, natív ellenőrző, saját VM, majd natív Sunless-program. |
| D5 · Memóriamodell | Elfogadva | Egyedi tulajdonlás és rövid kölcsönzés. A részleteket erőforráspróbával kell igazolni. |
| D6 és D7 | Későbbi döntések | Gépi kód előállítása és az ügynökök integrációs jogai. |

A következő munkacsomag az M1 profil rögzítése és a diagnózisokhoz tartozó bemenet–elvárás párok elkészítése. A teljes motorhoz szükséges további területek a kontrollált memóriaelrendezés, az idegen hívások pontos ABI-ja, a vektoros műveletek, a közvetlen pufferelérés és a teljesítménykeretek. Ezeket a nyelvmag önmagában még nem biztosítja.

## A függelék · Formális nyelvtan

A szabályonként egy soros EBNF-ben az idézett elem terminális. Az egymásutániság összefűzés, a függőleges vonal választás. A zárójel csoportosít. A kérdőjel opcionális, a csillag nulla vagy több, a plusz egy vagy több előfordulást jelöl. A name, number és string lexikai elemeket a 2. fejezet határozza meg. A file a teljes bemenetet elfogyasztja. A típus- és hatásellenőrzés a nyelvtan után történik.

```ebnf
file = "module" path use* decl+
use = "use" path "as" name
path = name ("." name)*
decl = "pub"? (record | variant | constant | op | system | proc)
record = "record" name params? fields "end"
variant = "variant" name params? "[" arm+ "]" "end"
arm = name fields
constant = "const" name ":" type ":=" expr "end"
params = "types" "[" param+ "]"
param = name ("requires" "[" path+ "]")?
type = path ("<" type ("," type)* ">")?
fields = "[" field* "]"
field = name ":" type
header = "in" fields "read" fields "edit" fields "fx" "[" effect* "]"
effect = name ("." (name | "read" | "spawn"))*
op = "op" name params? header "out" type binding* "give" expr "end"
binding = "let" field ":=" expr
system = "system" name header binding* "next" "[" assign+ "]" "end"
assign = name ":=" expr
proc = "async"? "proc" name params? header "out" type "do" stmt* "give" expr "end"
stmt = binding | local | update | action | test | loop | each | early | group
local = "var" field ":=" expr
update = "set" name ":=" expr
action = "run" field ":=" call | "try" field ":=" call | "spawn" field ":=" call | "await" field ":=" name
test = "when" expr "do" stmt* ("else" stmt*)? "end"
loop = "while" expr "do" stmt* "end"
each = "for" name "from" expr "until" expr "do" stmt* "end"
early = "return" expr
group = "group" "do" stmt* "end"
expr = literal | name | "(" form ")"
form = cond | match | make | get | change | tag | move | ref | invoke
cond = "if" expr expr expr
match = "match" expr branch+
branch = "[" name "[" name* "]" expr "]"
make = "make" type "[" assign* "]"
get = "get" expr name
change = "with" expr "[" assign+ "]"
tag = "tag" type name expr*
move = "take" name
ref = "value" path
invoke = target expr*
target = path ("<" type ("," type)* ">")?
call = "(" target "[" expr* "]" "[" name* "]" "[" name* "]" ")"
literal = number | string | "true" | "false" | "unit"
```

A path több eleme az importoknál modulútvonalat, felhasználáskor aliasszal minősített nevet ad. A hatásoknál pedig az effect szabály engedi a read és spawn kulcsszavakat a pont után. A type és target generikus argumentumainak számát a deklaráció határozza meg. A szögletes listákban a határoló jelek és a nyelvtani szerkezet különítik el az elemeket. Nincs elhagyható elválasztó vessző.

## B függelék · Megfelelőségi esetek

Az alábbiak elvárt eredmények, nem lefuttatott programtesztek. A futtatóhoz később külön, géppel olvasható tesztadatok készülhetnek.

| ID | Helyzet | Elvárt eredmény |
|---|---|---|
| M1-01 | Advance törzse | Az add második gyermeke mul, argumentumai v és dt |
| M1-02 | I32 argumentum helyére true kerül | SL-T001 a true tartományán, I32 és Bool feltüntetésével |
| M1-03 | Két x paraméter | SL-N002, mindkét deklaráció helyével |
| M1-04 | Egy hiányzó zárójel után új op | SL-P001, a következő deklaráció megtalálható |
| M1-05 | Ékezetes megjegyzés, CRLF és hibás név | SL-N001 az eredeti UTF-8 bájtok szerinti helyen |
| M1-06 | Két paraméterű művelet egy bemenettel | SL-T002, elvárt 2 és kapott 1 |
| M2-01 | Advance(10,4,2) mint tesztbemenet | 18 |
| M2-02 | Hamis feltétel igaz ágában nullával osztás | A hamis ág eredménye, nincs osztási hiba |
| M2-03 | x=1, y=2, kétirányú csere | x=2, y=1 a next sorrendjétől függetlenül |
| M2-04 | Két célból a második túlcsordul | SL-R001, mindkét eredeti érték megmarad |
| M2-05 | Hiányzó, illetve ismételt next cél | SL-S001, illetve SL-S002 |
| M2-06 | SumBelow bemenete 4, 0, −1 | Sorrendben 6, 0, 0 |
| M3-01 | Mozgatott puffer újraolvasása | SL-M001, a take helyével |
| M3-02 | Azonos hely read és edit argumentumként | SL-M002 |
| M3-03 | Result feldolgozásából hiányzik Err | SL-T003 |
| M4-01 | ReadAll hatás nélkül | SL-F001 a hívásnál |
| M4-02 | 1 048 577 bájtos fájl a Size példában | Err, részleges siker nélkül |
| G1-01 | Tick, x=10, ui=2, v=4, dt=0,5 | Futáskor x=12, szünetben x=10, mindkét esetben ui=2,5 |
| G1-02 | Szünet után 0,25 másodperc, v=4 | A szünetes előző esetből x=11, ui=2,75 |
| G1-03 | 0, 1, 1000 entitás | A felületi óra minden képkockán pontosan egyszer lép |
| G1-04 | A 15. fejezet módosítása, v=−12 vagy +12, x=10, dt=0,5 | x=6 vagy 14, v változatlan |
| S1-01 | Calculate bemenete 5, rendes befejezés | 25 |
| S1-02 | Normál csoportkilépés be nem várt feladattal | SL-A001 |
| AI-01 | Másik ügynök közben módosította a célt | SL-E001, írás nem történik |

**Kiadási feltétel.** A profil csak akkor tekinthető működőnek, ha a pozitív, negatív és korábbi regressziós esetekhez ténylegesen rögzített futási vagy elemzési eredmény tartozik. A nyelvtan szerkezeti ellenőrzése külön lépés a szemantikai és futási megfelelőségtől.


## M4.11 · ByteView részprofil

A ByteView beépített, olvasható, nem másolható nézettípus. Felhasználói deklarációban csak a read paraméter közvetlen típusaként írható. Az std.view.Open és std.view.Sub hívás közvetlenül egy match vizsgált kifejezése lehet. A Some ág kötése a saját ágára korlátozott. A kölcsönzés végéig a mögöttes puffer nem mozgatható. A None ág nem hoz létre kölcsönzést. Nézeten a byteLength, az eq, a ne és a csak olvasó paraméterként történő átadás megengedett. A take tiltott. A részleteket a [ByteView útmutató](../docs/human/views.md) tartalmazza.

## M4.14 · FileReader

A FileReader az std.file.Open műveletből származó, nem másolható, átlátszatlan beépített típus. A név foglalt. Az egyenlőség ugyanazon olvasó identitását vizsgálja. A tulajdonos take útján adhatja át. Az std.file.Size és ReadAt read paraméterként kölcsönzi. A hivatkozások megszűnésekor a VM lezárja a megnyitott fájlt. Az API-t a [részleges olvasás útmutatója](../docs/human/partial.md) ismerteti.
