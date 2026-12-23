# A Sunless szemantikai ellenőrző használata

## Egy fájl ellenőrzése

A projekt gyökeréből futtasd a parancsokat. Az SLB4 modulnak olvasási jogosultság kell. A vizsgált programot az ellenőrző nem futtatja.

~~~sh
make
./sunless verify compiler_sun/checker.slb
./sunless --steps 500000000 --allow-read examples exec compiler_sun/checker.slb Check m3.sun
./sunless --steps 500000000 --allow-read tests/negative exec compiler_sun/checker.slb Check argument.sun
~~~

A második ellenőrzésben a true argumentum I32 helyére kerül. A gépi eredmény az Ok ágon belüli Failed érték, SL-T001 kóddal, 124-es kezdő és 128-as kizáró bájtpozícióval. A VM sikeres kilépése az ellenőrző program lefutását jelzi. A hívónak külön meg kell vizsgálnia az eredményt.

## Több modul, motorpélda és önellenőrzés

A [csomagoló](../../tools/check_bundle.py) az importokat a gyökérből gyűjti össze. A forrásfájlokat mélységi sorrendben egy sortöréssel kapcsolja össze. A gyökér kerül előre. A gépnek csak az összefűzött forrást kell engedélyezni. A gazda számára megbízható projektkönyvtárat válassz. A csomagoló fejlesztői segédeszköz, a projektbetöltő fájlrendszeri védelmét nem helyettesíti.

~~~sh
work=$(mktemp -d)
python3 tools/check_bundle.py examples/engine/src/App.sun "$work/engine.sun"
python3 tools/check_bundle.py compiler_sun/Check.sun "$work/self.sun"
./sunless --steps 500000000 --allow-read "$work" exec compiler_sun/checker.slb Check engine.sun > "$work/engine.json"
./sunless --steps 500000000 --allow-read "$work" exec compiler_sun/checker.slb Check self.sun > "$work/self.json"
~~~

A beágyazott standard modulok host és intrinsic deklarációit az induló C fordító biztosítja. A csomagoló ugyanazokat az aláírásokat olvassa ki a compiler/stdlib.c forrásból. Az A függelék szerinti nyelvtanhoz a külső belépési pontok helyére azonos típusú None vagy Err eredményt adó törzset illeszt. Az ellenőrző csak a szerződést használja. Az így készült csomag kizárólag elemzési bemenet. Egy felhasználói modulban megadott std névtér hitelességét a gazdának kell ellenőriznie.

## Újrafordítás

~~~sh
./sunless build compiler_sun/Check.sun "$work/checker.slb"
./sunless verify "$work/checker.slb"
cmp compiler_sun/checker.slb "$work/checker.slb"
~~~

A teljes forrásfordítást még a C referencia végzi. Az ellenőrzőhöz a VM és a bemeneti bájtok elegendők. Az M6.4 lépcső feladata a bájtkód előállítása.

## Kimenet

A Check belépési pont Result<Outcome,IoError> értéket ad. Az Err az olvasás hibáját jelzi. Az Ok kétféle Outcome értéket tartalmazhat.

- A Failed a determinisztikus első diagnosztika. A code a C-kompatibilis hibakód, a startByte és endByte az összefűzött UTF-8 forrás nullától induló, jobbról nyílt tartománya. A category privát név elérése vagy nyilvános szerződésből elérhető privát típus esetén SL-N003. Az eredeti kód rendre SL-I006 vagy SL-I009.
- A Checked első értéke a szemantikai bejegyzések listája, a második az [AST, a tokenek és az importkapcsolatok](parser.md). A tokentartományok a bemenetre hivatkoznak. Az elemzés közben a forrást is őrizd meg.

## A szemantikai táblák

A Fact bejegyzések egytől számozott azonosítókat használnak. A nulla hiányzó előzményt jelent. A site, extra és prev mezők jelentése a tagId szerinti.

| tagId | Jelentés | site | ty | extra | prev |
| --- | --- | --- | --- | --- | --- |
| 1 vagy −1 | Internált típus vagy típusargumentum | Konstruktor | Argumentumlista vagy típus | Következő argumentum | Korábbi típus |
| 2 | Kötés | Névtoken | Típus | Hozzáférés | Előző aktív kötés |
| 3 | Állapotváltás | Művelet tokenje | Kötés | Állapot | Korábbi állapot |
| 4 | Kifejezés | Első token | Következtetett típus | Utolsó token, beleértve | 0 |
| 5 | Élő ByteView kölcsönzés | Mintacímke | Forráskötés | 0 | Külső kölcsönzés |

A kötésmódok 0 helyi változatlan, 1 var, 2 read, 3 edit, 4 in. Az állapotváltások 0 inicializált, 1 elmozgatott, 2 kezelt Result. Az állapotnapló az alternatív végrehajtási utakat is tartalmazza. A sorok forrássorrendű újrajátszása önmagában nem ad helyes állapotot.

Az 1–10 primitív azonosítók sorrendje I32, U64, F32, F64, Bool, Unit, Text, Bytes, IoError, FileReader. A ByteView azonosítója 14. A 11, 12 és 13 konstruktor az Option, Result és List. Az internált típus azonosítója 32 plusz a bejegyzés sorszáma. A név szerinti típus kulcsa 100 plusz a deklaráció egytől számozott AST-azonosítója. A típusparaméter azonosítója 1 000 000 plusz a név tokenindexe. A pozitív típusbejegyzés Copy tulajdonságot jelöl. A [mérőprogram](../../tests/m6_check.py) normalize függvénye megmutatja a bejegyzések feloldását típusnevekre.

A Resolve.Symbols legfeljebb nyolc ASCII karakterből álló nevekhez hétbites számjegyeket használ. Egy név kulcsát balról jobbra a korábbi érték 128-szorosa és a következő ASCII kód összege adja. A hosszabb nevek pontos bájtegyezést igényelnek. A primitív műveletek gyors felismerése ezzel a jelöléssel történik.

## Határok

A bemeneti keret 1 MiB, modulonként 32 768, a teljes gráfra 49 152 token. A C betöltő a köztes EOF tokeneket is számolja. A csomagolt forrásban egyetlen fizikai EOF szerepel, ezért az ellenőrző minden modulhatárnál egy további helyet számít a közös keretbe. A VM 32 MiB halommal és 128 híváskerettel működik. A szemantikai elemző a kombinált utasítás- és kifejezésmélységet 82 szinten korlátozza. A példákban használt 500 milliós [utasításkeret](profile.md) a `--steps N` kapcsolóval módosítható. Az elemzés az első hibánál leáll. A korlátok közelében az erőforrások elfogyása a VM saját hibajelzésével is járhat.
