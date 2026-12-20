# A Sunless parser használata

A belépési pont két argumentuma a gazda által engedélyezett könyvtárhoz viszonyított forrásútvonal és a lexer profilja. A false a C-kompatibilis profil, a true a [specifikációs profil](lexer.md). A parser mindkettőnél az A függelék nyelvtanát használja.

~~~sh
make
./sunless verify compiler_sun/parser.slb
./sunless --steps 500000000 --allow-read examples/engine/src exec compiler_sun/parser.slb Parse App.sun false
~~~

Önálló újrafordításhoz új kimeneti fájl szükséges.

~~~sh
work=$(mktemp -d)
./sunless build compiler_sun/ParseDriver.sun "$work/parser.slb"
cmp compiler_sun/parser.slb "$work/parser.slb"
~~~

A Parse egyetlen fájlt dolgoz fel. Az importokat megőrzi a fában, a függőségekhez nem nyúl. A Bundle az első modulból indulva oldja fel a hivatkozásokat. Egyetlen UTF-8 állományt vár, amelyben a gazda sortöréssel elválasztva adja át a modulokat. Minden modulútvonalhoz egy forrás tartozzon. Az indexek és bájtpozíciók a teljes átadott állományra vonatkoznak. A modulkeresés, a könyvtárjogok és a szabványos könyvtár forrásainak biztosítása a gazda feladata.

~~~sh
cat > "$work/input.sun" <<'SUN'
module App
use Lib as L
pub op Main in [] read [] edit [] fx [] out I32 give (L.Answer) end
module Lib
pub op Answer in [] read [] edit [] fx [] out I32 give 42 end
SUN
./sunless --steps 500000000 --allow-read "$work" exec "$work/parser.slb" Bundle input.sun false
~~~

## Az eredmény olvasása

Az I/O réteg Result típust ad vissza. Az Ok ágban a Parsed egy teljes Tree értéket, a Failed egyetlen Diagnostic értéket tartalmaz. Az Err gazdahibát jelez. A bemenetet a hívó őrzi meg, így a pontos lexémák és nevek további szövegmásolatok nélkül olvashatók.

- A tokens elemeinek startByte és endByte mezője nullától induló, jobbról nyílt bájttartományt ad. Az EOF üres intervallum. A code mezőben 0 az EOF, 1 az azonosító, 2 az egész, 4 a tizedes és 5 a szöveg. Az írásjelek az ASCII kódjukat kapják, a kettőspont és egyenlőségjel együtt 61. A 100–148 kódok megfeleltetése a Parser.Classify eljárásban szerepel.
- A nodes lista utórendben épül. Az i indexű csomópont részfája a base indextől i-ig terjed, mindkét határt beleértve. Ha base egyenlő i-vel, a csomópont levél. Az utolsó közvetlen gyermek indexe i−1. Az előző testvért a gyermek base értéke előtti indexen találjuk, amíg a szülő részfáján belül maradunk. A first és limit a tokenlista jobbról nyílt szelete. A záró token a szelet része.
- A links lista elemei tokenindexek. A site egy importált útvonal elejére vagy egy minősített hivatkozás tagjára, a target a feloldott modul vagy deklaráció nevére mutat.
- Szintaktikai hibánál az SL-P001 startByte és endByte mezője a hibás token vagy az EOF helye. Az expected adja a várt elemet, az openStart és openEnd a kapcsolódó nyitó helyét. Deklarációt záró end esetén ez a C referencia szerint a deklaráció neve. A lexikai hibát az SL-L001, a mélységkorlátot az SL-V001 jelzi.

| kind | Csomópont |
| --- | --- |
| 104–109 | record, variant, const, op, system, proc |
| 121–128, 130–131, 134–135 | A megfelelő utasítás kulcsszava |
| 137–144 | if, make, get, with, match, tag, take, value |
| 200, 201, 202 | Fájl, modulfejléc, import |
| 203, 204, 205, 206 | Típus, mező, match ág, mezőértékadás |
| 207, 208, 209 | Eljáráshívás, mezőlista, típusparaméterek |
| 210, 211, 212 | Atomi kifejezés, művelethívás, variant ág |

A fejléc, a deklarációk láthatósága, a hatások, az ágak határai és a hívás három argumentumlistája a csomópontok tokenszeleteiből érhetők el. A beágyazás limitje típusoknál 16, kifejezéseknél és utasításoknál külön-külön 96. A VM vermének védelmében a kombinált utasítás- és kifejezésmélység 100, a modulbejárás mélysége 110 lehet. A bemenet legfeljebb 1 MiB és 32 768 forrástoken. A gazda utasításkerete és a VM memóriakerete külön korlát.
