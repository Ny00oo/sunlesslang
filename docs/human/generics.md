# Generikus op műveletek · M4.6

Egyetlen művelet több típushoz is használható. A típusargumentumot a hívó adja meg. A fordító a hívások előtt a deklarált megkötések alapján ellenőrzi a törzset, így egy soha nem hívott hibás sablon is fordítási hibát okoz.

~~~sunless
module Utility
pub op Twice types [T requires [Number Copy]]
  in [x:T] read [] edit [] fx [] out T
  give (add x x)
end
~~~

Az (U.Twice<I32> 21) eredménye 42, az (U.Twice<F32> 1.25) eredménye 2.5. A két művelet saját konkrét típusokkal kerül a bájtkódba. A második I32 hívás újrahasználja az első példányt.

## Kipróbálás

A kicsomagolt Sunless könyvtárból indulj.

~~~sh
SL="$PWD/sunless"
cd examples/generic
"$SL" check
"$SL" project --json
"$SL" describe src/App.sun Utility.Twice
"$SL" describe src/App.sun 'Utility.FourTimes<I32>'
"$SL" run
file=$("$SL" build)
"$SL" exec "$file" Score 7
"$SL" exec "$file" Move 1,2 8,9 true
~~~

A projekt Main eljárása 0-val lép ki. A Score kétszeres és négyszeres értéket ad össze, így 7 bemenetre 14 + 28 = 42. A Move a megadott logikai feltétellel a célpontot választja, eredménye {"x":8,"y":9}. A parancssorban a szögletes típusargumentumokat tartalmazó nevet idézőjelbe kell tenni, hogy a shell ne kezelje átirányításként.

A [Utility.sun](../../examples/generic/src/Utility.sun) három sablonjából a [hívó](../../examples/generic/src/App.sun) fordításakor négy példány készül.

| Példány | Felhasználás |
|---|---|
| Utility.Twice<I32> | A Score és a FourTimes<I32> összesen három hívási helye |
| Utility.Twice<F32> | A Main skálázási próbája |
| Utility.FourTimes<I32> | A Score második tagja |
| Utility.Choose<Point> | A Move pontválasztása |

## Megkötések

| Megkötés | Mit enged meg a törzsben |
|---|---|
| Copy | A paraméter ismételt érték szerinti használatát. Egy rekord akkor Copy, ha minden mezője az. |
| Number | A közös számtani műveleteket és a rendezési összehasonlítást I32, U64, F32 és F64 esetén. Következik belőle a Copy és az Equatable. |
| Integer | Az I32 és U64 által támogatott egész műveleteket, köztük a rem maradékképzést. Következik belőle a Number. |
| Equatable | Az eq és ne összehasonlítást. Szöveg read paraméterként másolás nélkül átadható. |

Minden felsorolt megkötésnek teljesülnie kell. A Number és Integer az előjel nélküli U64 típust is elfogadja, így a neg használatát egyik sem garantálja. A megkötés nélküli bemenetet a take kifejezéssel lehet tulajdonostul továbbadni.

~~~sunless
module Transfer
pub op Id types [T]
  in [x:T] read [] edit [] fx [] out T
  give (take x)
end
~~~

Az (Id<Text> "alma") és az (Id<Option<I32>> (tag Option<I32> Some 3)) is érvényes. Több paramétert szóközzel választunk el a deklarációban, például types [T requires [Copy] U]. A hívásnál vessző szükséges, például (First<I32,Text> 42 "adat").

## Diagnosztika és AI-lekérdezés

| Kód | Mit vizsgálj meg |
|---|---|
| SL-G001 | Hiányzik, üres vagy hibás hosszú a típusargumentumlista. |
| SL-G002 | A konkrét típus vagy a hívó saját paramétere nem teljesít egy megkötést. A related mező a típusparaméter helyére mutat. |
| SL-G003 | A deklaráció hibás, a megkötés ismeretlen vagy a művelethez túl gyenge. |
| SL-M003 | Nem másolható értéket használsz tulajdonátadás nélkül. |
| SL-V001 | A fordító elérte valamelyik erőforráskorlátot, például folyamatosan mélyülő típusargumentumok esetén. |

A graph és a project --json graph.specializations listája a ténylegesen létrehozott példányokat tartalmazza. A describe a sablon nevével a typeParameters és instances mezőt adja, a konkrét névvel a typeArguments mezőt. A requires lista a megkötésekből következő képességeket is mutatja. A sablon calls listája jelképes típusokat tartalmazhat. A fordító az aliasok helyett a deklarációt és a rendezett típusazonosítókat használja az újrafelhasználáshoz. A két modulban azonos néven deklarált rekord külön típus.

## A profil határai

- Az M4.6 a projektprofilban működik. A check4 és a projekt check támogatja. A generikus deklaráció a fájlnévvel futó parancsokban is bekapcsolja a modulútvonal ellenőrzését.
- Az M4.6-ban csak op deklarálhat típusparamétereket, legfeljebb nyolcat. Az [M4.7](records.md) a generikus record típust is támogatja. Az [M4.8](variants.md) a generikus variant típust is kezeli. A generikus proc, system, Send és az automatikus típusargumentum-következtetés későbbi feladat.
- A fordító legfeljebb 128 szimbolikus típushelyet használ a paraméterekre és az ezeket tartalmazó típusokra együtt. A sablonok, a közönséges műveletek és a konkrét példányok közös kerete 1024. A teljes példánynév legfeljebb 255 bájt.
- A példányosítás az aktuális fordításra érvényes. A sablont önmagában ellenőrizni és lekérdezni lehet. Önálló bájtkódhoz legalább egy konkrét művelet kell. Közvetlenül egy kezdőmodulbeli, nem generikus művelet indítható.
