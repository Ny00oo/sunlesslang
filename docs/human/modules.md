# Többfájlos program az M4.1 profilban

A Game modul a Step eljárásból indítja a fizikai lépést. A Physics rendszer a Math modul Advance műveletét használja tengelyenként. A Game és a Physics ugyanonnan veszi a Position és Velocity típusokat. A fordító csak egyszer olvassa be az Engine.Types modult, ezért mindkét helyen ugyanazt a típust kapjuk.

~~~sunless
module Game
use Engine.Types as T
use Engine.Physics as Physics

pub proc Step
  in [dt:F32 start:T.Position speed:T.Velocity] read [] edit [] fx []
  out T.Position
  do
    var p:T.Position := start
    run done:Unit := (Physics.Integrate [dt] [speed] [p])
  give p
end
~~~

## Kipróbálás a csomag gyökeréből

~~~sh
./sunless check4 --json examples/project/Game.sun
./sunless graph examples/project/Game.sun
./sunless run examples/project/Game.sun Step 0.5 10,20,30 4,-2,6
./sunless build examples/project/Game.sun sajat-jatek.slb
./sunless verify sajat-jatek.slb
./sunless exec sajat-jatek.slb Step 0.5 10,20,30 4,-2,6
~~~

A build új fájlnevet igényel. A két futás eredménye egyaránt `{"x":12,"y":19,"z":33}`. A z koordináta például 30 + 6 × 0,5 = 33. A csomagban az examples/project/Game.slb már le van fordítva.

## Útvonal és láthatóság

Alapesetben a kezdőfájl könyvtára a forrásgyökér. A modulútvonal pontjai könyvtárhatárok. Az Engine.Physics fájlja Engine/Physics.sun. A use mindig a közös gyökérből indul. Beágyazott kezdőmodulhoz a gyökér explicit megadható. A parancssori fájlút továbbra is a munkakönyvtárhoz viszonyított.

~~~sh
./sunless --root examples/project check4 examples/project/Engine/Physics.sun
python3 tools/context.py examples/project/Game.sun Engine.Physics.Integrate --human
~~~

A use sorok a fejléc után, az első deklaráció előtt állnak. Minden importnak saját alias kell. Az alias csak az adott fájlban használható. A Game közvetlenül csak a T és Physics aliasokat látja. A Math eléréséhez új use sor kellene. A Math.Scale privát, ezért csak a saját moduljában hívható. A pub műveletek bemenetei, eredményei és a publikus adattípusok mezői csak nyilvános típusokat tartalmazhatnak. Ez az Option és Result belsejére is vonatkozik. A rekord és variant nevét a deklaráló modul azonosítja.

A check4 és a graph minden esetben ellenőrzi a modulutat. A run, build és describe az első use, a --root, az IoError vagy a nem üres fx lista hatására vált erre a profilra. Import nélküli egyfájlos programhoz megmarad a régi névkezelés. A check, check2 és check3 az eredeti profilokat ellenőrzi. A run és exec a kezdőmodul rövid nevű műveleteit indítja, a teszteléshez a helyi privátakat is. A describe a függőségek publikus műveleteit teljes modulnévvel kérdezi le.

## Diagnosztika AI-szerkesztéshez

A graph a függőségeket a felhasználó modul előtt sorolja, az azonos szintű ágakat az importok sorrendjében járja be. A snapshotId a bejáráskor elsőként felfedezett modulok sorrendjében, a kezdőmodullal indulva számolt SHA-256. Minden rész a modulnév, kettőspont, decimális bájthossz, kettőspont és a pontos forrásbájtok sorozata. A teljes gráf betöltése előtti hibáknál csak a kezdőfájl lenyomata érhető el. Hibás jelentés azonosítóját ne használd a teljes projekt gyorsítótárazásához.

A check4 --json jelentésében a span.source és a related.source a gyökérhez viszonyított fájlút. A fejléc azonosítása előtti hibánál a felső szintű source az irányadó. A start és end nullától számolt bájthatárok, a végpont kizárt. A line és column egytől indul. Például SL-I006 esetén a span a használatra mutat, a related pedig a privát deklarációra. Ellenőrizd a modul publikus felületét, mielőtt láthatóságot változtatsz.

| Kód | Jelentés |
|---|---|
| SL-I001 | Az import nem olvasható vagy nem szabályos fájl |
| SL-I002 | A modul neve és az útvonal eltér |
| SL-I003 | Az importlánc körbeér |
| SL-I004 | Egy alias többször szerepel |
| SL-I005 | Az alias nincs importálva ebben a fájlban |
| SL-I006 | Privát vagy közvetlenül nem indítható név |
| SL-I007 | Két elért modulút csak kis- és nagybetűkben tér el |
| SL-I008 | Az std névtér foglalt |
| SL-I009 | Privát típus kerülne a nyilvános felületre |

## Határok

Egy gyökér, legfeljebb 128 modul és 1024 import. Az összes forrás legfeljebb 1 MiB a fájlok közti egybájtos elválasztókkal. A 0.6.3 kiadástól egy fájl legfeljebb 32 768, a modulgráf összesen 49 152 tokent tartalmazhat a köztes fájlvégekkel együtt. A tárolt típusnév legfeljebb 95, a művelet neve 255 bájt a modulnévvel együtt. Az importok útvonalában szimbolikus link nem használható. Az ellenőrzés csak az elérhető fájlokat vizsgálja. A későbbi profilok a [projektleírót](project.md), valamint a [std.console és std.text modulokat](effects.md) is támogatják.
