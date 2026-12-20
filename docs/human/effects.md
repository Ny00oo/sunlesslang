# M4.3 · Kiírás és szöveg

A kicsomagolt Sunless könyvtárban az alábbi parancsok ellenőrzik, majd elindítják a mellékelt programot.

~~~sh
SL="$PWD/sunless"
cd examples/hello
"$SL" check --json
"$SL" project --json
"$SL" --allow console.write run
~~~

A várt kimenet egyetlen sor, a szövege Sunless Engine. A sortörést a program adja meg.

~~~sunless
module App
use std.console as Console

pub proc Main
  in [] read [] edit []
  fx [console.write]
  out I32
  do
    run status:Result<Unit,IoError> := (Console.Write ["Sunless Engine\n"] [] [])
  give (match status [Ok [done] 0] [Err [reason] 1])
end
~~~

A két engedélyezési lépés külön vizsgálható. Ha az fx lista üres, a fordító SL-F001 hibát ad a hívásnál. Ha a lista helyes, a program lefordítható. Engedély nélküli indításkor a gazda még a belépés előtt SL-F002 hibával és 5-ös kóddal áll meg. A --allow console.write pontosan az adott folyamatra érvényes. A build és a verify nem végez programkiírást.

A proc hívónak a hívott összes deklarált hatását fel kell sorolnia. A fordító minden run és try hívásnál ellenőrzi a részhalmazt. Az op és system hatáslistája üres. A check4 és a projekt check SL-F003 figyelmeztetést ad, ha egy proc deklarálja a hatást, de egyetlen hívásához sem kell. Ez közvetlen hívási éleket vizsgál. A deklarált engedélyt a gazda ilyenkor is kéri.

## A standard felületek

| Művelet | in | read | Kimenet | fx |
|---|---|---|---|---|
| std.console.Write | message:Text | üres | Result<Unit,IoError> | console.write |
| std.text.ByteLength | üres | s:Text | U64 | üres |
| std.text.IsEmpty | üres | s:Text | Bool | üres |
| std.text.Equal | üres | a:Text b:Text | Bool | üres |

Mindegyik edit listája üres. A szövegműveletek tiszta op deklarációk. A read paraméterhez kötést adj át. A ByteLength az UTF-8 bájtjait számolja, így az é🌑 szövegre 6-ot ad. Az Equal bájtsorozatot hasonlít össze, Unicode-normalizálás nélkül.

~~~sunless
module Size
use std.text as S

pub op Measure
  in [word:Text] read [] edit [] fx []
  out U64
  give (S.ByteLength word)
end
~~~

A Write átveszi a szöveget. Kötött, saját tulajdonú szöveg esetén a bemenet például [(take message)]. A gazda a bájtokat a standard kimenetre küldi, majd üríti a puffert. Hiba esetén az Err ág IoError rekordjának code:I32 mezője a Linux errno értéket tartalmazza, ismeretlen esetben EIO-t. A mező elérhető a (get reason code) kifejezéssel. A már kiírt bájtok megmaradhatnak. A példában a program 1-es visszatérést választ az Err ágon. A gazda engedélyének hiánya indítási hiba, ezt a match nem kezeli.

## Elmentett program

~~~sh
file=$("$SL" build)
"$SL" verify "$file"
"$SL" --allow console.write exec "$file" Main
~~~

A verify válasza OK SLB3. A fájlszintű exec a szöveg után a Main eredményét, itt 0-t is kiírja. A projekt run csak a program kiírását jeleníti meg, az eredmény a folyamat kilépési kódja.

A project --json entryEffects mezője az alkalmazás Main deklarációját írja le. Könyvtárnál üres, az egyes műveleteket a describe paranccsal vizsgáld. A gráfban a builtin jelölésű std útvonalak virtuálisak. Az azonos nevű helyi fájl nem helyettesíti őket. A projekt- és moduljelentések a kompatibilitás miatt továbbra is az M4.2, illetve M4.1 profilnevet viselik.
