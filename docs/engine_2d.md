# Sunless Engine 2D, 2.5D és 3D · M10.0

## M10.0 · Sanctum Terrain

A `SanctumTerrain.sun` harc nélküli, szabadon bejárható 3D völgy. Kövesd a boltozat alatt futó ösvényt a fahídig, majd mássz fel a túlparti szentélyhez. A lebegő szigeteket repülő kamerával is körbejárhatod. A jelenetet a CPU rajzolja, OpenGL és külön grafikus könyvtár nélkül.

~~~powershell
.\sunless.exe check examples\engine3d\SanctumTerrain.sun
.\sunless.exe --steps 500000000 --allow console.write run examples\engine3d\SanctumTerrain.sun
~~~

| Vezérlés | Művelet |
|---|---|
| WASD | Mozgás a kamerához viszonyítva |
| ← → / ↑ ↓ | Forgatás és döntés |
| Space | Ugrás követőnézetben |
| C | Váltás a követőnézet és a repülő kamera között |
| Space / Ctrl | Emelkedés és süllyedés repülés közben |
| R / F11 / Esc | Alaphelyzet, teljes képernyő, kilépés |

A HUD a követett karakter vagy a szabad kamera koordinátáit és az alatta levő felszín magasságát centiméterben mutatja. A `--ai-guide` a `Begin3D`, `Tri3D` és `Quad3D` aláírását is tartalmazza.

### A 3D rajzolás szerződése

~~~sun
use std.console.draw as D
pub proc Begin3D in [width:I32 height:I32 fov_deg:I32 cam_x:I32 cam_y:I32 cam_z:I32 yaw:I32 pitch:I32] read [] edit [] fx [console.write] out Unit
pub proc Tri3D in [x1:I32 y1:I32 z1:I32 x2:I32 y2:I32 z2:I32 x3:I32 y3:I32 z3:I32 color:I32] read [] edit [] fx [console.write] out Unit
pub proc Quad3D in [x1:I32 y1:I32 z1:I32 x2:I32 y2:I32 z2:I32 x3:I32 y3:I32 z3:I32 x4:I32 y4:I32 z4:I32 color:I32] read [] edit [] fx [console.write] out Unit
~~~

A logikai kép bal felső sarkában legfeljebb 600×400 képpontot használhatsz. A `G.Frame` után rajzold meg a hátteret, majd a `D.Begin3D` hívásával indíts új mélységtesztet. A színpuffer megmarad. A függőleges látószög 15–150 fok. A forgatás és a döntés tizedfokban értendő. Nulla állásban +Z felé nézel, jobbra +X, felfelé +Y. Pozitív yaw jobbra fordít, pozitív pitch felfelé dönt. A 2D kamera eltolása nem érinti a 3D csúcsokat.

~~~sun
run camera:Unit := (D.Begin3D [600 400 65 0 0 0 0 0] [] [])
run floor:Unit := (D.Quad3D [-200 -70 80 -200 -70 600 200 -70 600 200 -70 80 8257605] [] [])
run peak:Unit := (D.Tri3D [-100 -70 300 0 90 300 100 -70 300 6549504] [] [])
~~~

Az elülső lap csúcsai a képernyőn az óramutató szerint következnek. A négyszög két háromszöge az 1–3 átlón osztozik. A közeli vágósík 10 egység. A motor képpontonként interpolálja a mélység reciprokát. A napfény a világkoordinátákból számolt normálistól függ, a köd a távolsággal erősödik.

Az RGB szín átlátszatlan. Ha a felső bájt nem nulla, a motor azt használja fedettségként (1–255, az egész szín előjeles I32). Az áttetsző lapokat a tömör lapok után, távolról közelre rendezve rajzold. Utoljára jöhet a 2D HUD. A következő `G.Frame` lezárja a menetet.

A terep 20×20 cellából áll. A `Ground` a négy sarokból bilineárisan számol magasságot. A `Surface` a hídon és a lépcsőkön az épített felületet használja. A `Step` 20 ms-os fizikai lépésben kezeli az ugrást és a talajfogást. A háromszögekre bontott felszín és a bilineáris magasság nem sík cellák belsejében kissé eltérhet.

A `runtime/raster3d.c` önálló C17 modul. A grafikus ablakot és a felületet Windows alatt a Win32 adapter biztosítja. A `py -3 tests/m10_0_terrain3d.py` a `mingw32-make windows win-engine.exe` után futtatható.

## M9.5 · AZARISZ

Az `examples/engine2d/azarisz.sun` belső nézetes akció-RPG. A katakomba három termét két tolóajtó választja el. A térképen a türkiz pont egyszer használható gyógyító oltár, az arany pont 100 XP-t érő láda. Nyisd ki a keleti kaput, és győzd le a Kriptakirályt. A második fázisban távolról támad, az utolsó harmadban felgyorsul.

~~~powershell
.\sunless.exe check examples\engine2d\azarisz.sun
.\sunless.exe --steps 500000000 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\azarisz.sun
~~~

A címképernyőn kattints egy kártyára, vagy nyomd meg az 1, 2, 3 egyikét. Harcban ugyanezek a billentyűk a képességeket indítják. Mindegyik 20 manába kerül.

| Kaszt | 1 | 2 | 3 |
|---|---|---|---|
| Blader · Erő | Keresztvágás, erős vérzés | Pengepörgés körben | Vérszomj, gyorsítás és bónusz vérző cél ellen |
| Crosser · Elme | Három lézersugár | Hátralökés és kábítás | Mana- és pajzstöltés |
| Trapper · Ügyesség | Ötlövetű sorozat | Lassító, sebző csapda | Hátraugrás és gyógyítás |

- **WASD** mozgat, **← / →** forgat. **F / Tab** a legközelebbi, fal által nem takart ellenfélre rögzíti a nézetet. Ismételt lenyomás feloldja.
- **Bal egér / Enter** háromlépcsős kombó. **Jobb egér / Q** az első 220 ms-ban hárít és kábít, utána blokkol. A Crosser visszaveri a sebzést. A zöld sáv a védekezéshez is használt állóképesség.
- **Shift / Space** kitérés 35 állóképességért. **E** használja az oltárt, a ládát vagy az ajtót.
- **P** szünet, **R** új kasztválasztás, **M** négy hangállapot, **F11 / Alt+Enter** teljes képernyő, **Esc** kilépés.

### Szimuláció és tesztelés

A játék 20 ms-os lépésekben halad. A `Recover` a blokkolást, a kitérést és a töltési időket kezeli. A `Cast` egy alkalommal vonja le a költséget. A `Shot` határozza meg a sorozat egyes találati időpontjait. A `Find` és a `Battle` minden lövésnél újra ellenőrzi a rálátást. Egy kitérés 9 lépésig véd. A Blader vérzése 50 lépésenként sebez, négy másodpercen át.

A minitérképet és a takarásvizsgálatot a `std.console.ray` végzi. Az ellenfelek 16×16-os képei a mélységpufferbe kerülnek. A fegyvereket és a HUD-ot a játék a `V.Present` után rajzolja. A Crosser pajzsához a `Shield` egyszer állítja elő a 21×21-es RGBA8 maszkot. Az új billentyűk a `G.Down` hívásban a Tab (9), Shift (16) és F (70).

A `py -3 tests/m9_5_azarisz.py` ellenőrzi és fordítja a játékot. A `Smoke` grafika nélkül vizsgálja a szabályokat. A kasztonkénti próbák ablakban futnak, a `Trial` pedig zárt ajtónál kezdi a főterem tesztjét, majd átkel a nyitott kapun és végigjátssza a három fázist.

## Kitöltött kör és vonal

~~~sun
use std.console.draw as D

pub proc Circle in [cx:I32 cy:I32 radius:I32 rgb:I32] read [] edit [] fx [console.write] out Unit
pub proc Line in [x1:I32 y1:I32 x2:I32 y2:I32 rgb:I32] read [] edit [] fx [console.write] out Unit
~~~

A két művelet a `G.Frame` megnyitása után az aktuális háttérpufferbe rajzol. A következő `G.Frame` mutatja meg az eredményt. Futtatáskor add meg a `--allow console.write` engedélyt.

~~~sun
run trail:Unit := (D.Line [270 160 300 200 11955018] [] [])
run ball:Unit := (D.Circle [300 200 12 16766032] [] [])
run shine:Unit := (D.Circle [297 196 3 16775899] [] [])
~~~

- A `Circle` középpontja `(cx, cy)`. A körlemez határán levő képpontok is színt kapnak. A 0 sugarú kör egy képpont, a negatív sugár hiba.
- A `Line` egy képpont széles szakaszt rajzol mindkét végponttal. A végpontok felcserélése ugyanazt a képet adja. Azonos végpontokkal egy képpontot rajzol.
- Az `rgb` értéke 0 és 16777215 közé eső egész, képlete `65536 × R + 256 × G + B`. A tartományon kívüli szín hiba.
- Mindkét alakzat világkoordinátákat használ. A motor levonja a `D.Camera` eltolását, és az eredményt a 600×400-as képre vágja. A teljesen kívül eső alakzat is érvényes. Rögzített célkereszthez állítsd a kamerát `[0 0]` értékre a világ kirajzolása után, majd a következő világrajzolás előtt állítsd vissza.

## Ember Vale · Túlélés és képességfejlesztés

Az [Ember Vale](../examples/engine2d/SurvivorDemo.sun) túlélőjátékban a képességeid automatikusan elsülnek. Kezdetben csak a kardod van. Fordulj a közeledő ellenfelek felé, térj ki, majd menj közel a türkiz kristályokhoz. A felső XP-sáv megtelésekor a harc megáll, és három fejlesztés közül választhatsz.

A kibontott Windows-csomag gyökeréből indítsd. Az olvasási engedély az `ember_vale.mid` lejátszásához kell. A játék nem ír mentésfájlt.

Az Ember Vale saját, 64 másodperces d-moll zenéje folyamatosan ismétlődik. Az Ember Vale, az Orbit 09, a Nightfall és a Relay 11 játékban az **M** négy állapot között léptet. Induláskor mindkét hangcsatorna szól. Az első lenyomás után csak az effektek szólnak, a második után teljes a csend, a harmadik után csak a zene szól. A negyedik visszaállítja mindkettőt. A HUD mutatja a beállítást. A zene némítás közben is halad.

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\SurvivorDemo.sun
~~~

| Művelet | Irányítás |
| --- | --- |
| Indítás | Space, Enter vagy bal kattintás |
| Mozgás és fordulás | WASD vagy nyilak |
| Kártya választása | 1, 2, 3 vagy bal kattintás a kártyán |
| Kártyák közötti léptetés | Balra és jobbra nyíl, majd Enter vagy Space |
| Zene és hangeffektek | M |
| Szünet és folytatás | P |
| Újrakezdés vereség után | R |
| Teljes képernyő | F11 vagy Alt+Enter |
| Kilépés | Esc |

### Harc, kamera és fejlődés

A `Round` az indítóképernyő, a harc, a kártyaválasztás, a szünet és a vereség között vált. Csak harc közben hívja a `Step` eljárást, 40 ms-onként egyszer. Szintlépéskor törli a felhalmozott időt. A döntés alatt az ellenfelek, a lövedékek, a hűtési idők, a fagyás és a túlélési idő is állnak.

A pálya 2400 × 1600 pixel. A `Walk` az arénán belül tartja a játékost, és átlós mozgásnál csökkenti a lépéshosszt. A megálláskor megőrzött irányt arany jel mutatja. A `Ground` csak a kamera közelében lévő kőutakat, virágokat és lámpásokat rajzolja ki. A `D.Camera [0 0]` hívás után az `Overlay` képernyő-koordinátákban rajzol.

A hullám 15 másodpercenként erősödik. A nyitócsapat után egyre sűrűbben érkeznek a denevérek, majd a zombik és a páncélozott démonok. A legyőzött ellenfél helyén 2, 3 vagy 4 XP-t érő kristály marad. A mágnes 100 pixelen belül vonzza, 16 pixelen belül begyűjti. Az ellenfelek és kristályok közös listája legfeljebb 56 elemet tartalmaz. A játék legfeljebb 32 régi kristályt tart meg, és a 700 pixelnél távolabbi elemeket eltávolítja.

### A nyolc kártya

A `Draft` a játék kezdetének időzítéséből és a szimuláció lépéseiből származó álvéletlen magot használ. A `Pick` kizárja a már felajánlott lapokat és a maximális szintű csizmát, páncélt. Az `Upgrade` csak a szükséges XP-t vonja le, a többlet megmarad. A kártyán lévő szám a választás utáni rangot jelzi.

| Kártya | Hatás |
| --- | --- |
| Crescent Slash | A `Swing` rögzíti az indulási pontot és az irányt. A szélesedő sarló 7 lépésen át halad előre. A `lastCut` megakadályozza, hogy ugyanaz a vágás kétszer sebezzen. A túlélő találatkor hátralökődik. |
| Sanctum Aura | 18 lépésenként a körön belül minden ellenfelet sebez. A sugár és a sebzés ranggal nő. |
| Explosive Fireball | A `Seek` a legközelebbi cél felé mozgatja a lövedéket. Becsapódáskor a `Resolve` minden, a robbanás körébe eső ellenfélre alkalmazza a sebzést. A területet táguló gyűrű jelzi. |
| Frost Orb | A becsapódás körüli 39 pixeles körben sebez. A `cold` számláló 75 lépésig, azaz 3 másodpercig lassít. A megfagyott ellenfél kék jégjelet kap. |
| Chain Lightning | 230 pixelen belül véletlenszerű kezdőpontot választ. A lánc legfeljebb 1 + rang különböző ellenfelet ér el. Az ív az előző célponttól indul. |
| Swift Boots | Lépésenként egy további pixel sebesség, legfeljebb öt fejlesztés. |
| Vitality Heart | +25 maximális HP és azonnal legfeljebb 45 gyógyítás. |
| Iron Armor | Rangonként 2 sebzést kivéd, legfeljebb 6 rangon. Egy találat legalább 1 HP-ba kerül. |

A `Smoke` grafika nélkül ellenőrzi a harcot, a kártyákat, az XP-t és a vereség utáni alapállapotot. A `Timed` az ablakot, a MIDI-t és a szintlépés alatti megállást teszteli. A `tests/m92.ps1` az élő ablakot is vezérli. A Windows-csomagban a `SurvivorDemo.png` a játékot, a `LevelUp.png` a kártyaválasztást mutatja.

## Orbit 09 · Űrlövölde és perzisztens toplista

Az [Orbit 09](../examples/engine2d/ShooterDemo.sun) felülnézetes űrlövölde. Törd át a drónok és elfogók hullámait, majd minden harmadik hullám végén küzdj meg a csatahajóval. A legjobb öt eredményt és az elért hullámot a játék megőrzi.

Az **1** a gyors lézer, a **2** az ötlövedékes szórófegyver, a **3** a lassabb, ötöt sebző ionágyú. A türkiz erősítő mindháromhoz két kísérőlézert ad. A fegyvereket tüzelés közben is válthatod.

A harmadik hullám végén Warden, a hatodik végén Mantis érkezik, utána felváltva térnek vissza. A hajótest kétharmadánál oldalnézetbe vált a játék, és jobbra tüzelsz. Az utolsó harmadban a kamera a hajód mögé kerül. A mozgás mindig a képernyő irányait követi.

A kibontott Windows-csomag gyökeréből futtasd. A csomag tartalmazza a mentési könyvtárat.

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write --allow-read examples\engine2d --allow-write examples\engine2d\save run examples\engine2d\ShooterDemo.sun
~~~

| Művelet | Irányítás |
| --- | --- |
| Indítás és folyamatos tűz | Space, Enter vagy bal egérgomb |
| Mozgás | WASD vagy nyilak |
| Zene és hangeffektek | M |
| Szünet és folytatás | P |
| Újrakezdés vereség után | R |
| Teljes képernyő | F11 vagy Alt+Enter |
| Kilépés | Esc |

A zöld csomag javít és rövid pajzsot ad, a türkiz 6,8 másodpercig két plusz lézert biztosít, az arany kristály 500 pontot ér. A felső sáv mutatja a védelmet, a fegyvert, a hullámot és a pontszámot. A **NEW RECORD!** sikeresen mentett új első helyet jelez.

### Mentési minta

Az olvasási gyökér az `examples/engine2d`, így az Orbit MIDI az `audio/orbit.mid`, a toplista a `save/highscore.dat` relatív néven érhető el. Az írási gyökér szűkebb, közvetlenül a `save` könyvtár. A játék már a címképernyő előtt betölti a toplistát.

~~~sunless
use std.fs as Fs
use std.fs.scores as Journal
~~~

A `Load` és a `Store` műveletei a következő mintát használják. A két írás külön ágon fut, mindkettő átveszi a bájtpuffer tulajdonjogát.

~~~sunless
run found:Result<Bytes,IoError> := (Fs.ReadAll ["save/highscore.dat" 8388608] [] [])
~~~

~~~sunless
when fresh do
  run init:Result<Unit,IoError> := (Fs.WriteAll ["highscore.dat" (take buf)] [] [])
  return init
end
run saved:Result<Unit,IoError> := (Journal.WriteAll ["highscore.dat" (take buf)] [] [])
~~~

- A belépési pont hatásai `fx [fs.read fs.write console.write]`. Hiányzó fájlnál az első művelet öt üres helyet ment. A hagyományos `WriteAll` továbbra is csak új fájlt hoz létre.
- A Windows-specifikus `std.fs.scores.WriteAll` szignatúrája `in [path:Text data:Bytes] read [] edit [] fx [fs.write] out Result<Unit,IoError>`. A gazda mindkét könyvtárengedélyt ellenőrzi. Csak az olvasási gyökér alatti `save` könyvtárral egyező írási gyökérben, kizárólag a `highscore.dat` fájlhoz fűzhet hozzá. Az adapter kizárólagos fájlkezelőt kér, tiltja a többszörös merev hivatkozásokat, és ellenőrzi, hogy az új sor egyetlen rangsorbeli beszúrás eredménye.
- Egy bejegyzés 24 bájt. Az ASCII `SLS1` fejlécet öt csökkenő sorrendű, little-endian U32 követi. A kulcs `pont × 1000 + hullám`. Nulla jelenti az üres helyet. A felső határ 999 999 pont és 999 hullám. Pontegyenlőségnél a magasabb hullám nyer.
- GameOver pillanatában a játék ismét beolvassa a táblát. Csak a bejutó eredmény kerül a naplóba. A fájl utolsó teljes sora az aktuális rangsor. Csonka vég, hibás adat vagy sikertelen mentés esetén a `SAVE UNAVAILABLE` felirat figyelmeztet. A méretkorlát 8 MiB. A napló újrakezdéséhez zárt játék mellett helyezd át a fájlt.

### Háttér, harc és hullámok

A `Space` a képkockaidőből számolja a függőleges görgetést. A három csillagréteg 5, 40 és 200 pixel/másodperc sebességű. Az oldalirányú eltolás `(300 − hajóX) / osztó`, ahol az osztó 32, 9 és 3. A köd és a gyűrűs bolygó külön sebességgel sodródik. A `D.Camera [0 0]` bekapcsolja a képszéli vágást.

A `Round` 20 ms-os szimulációs lépéseket használ. A `Fly` az egyenesen repülő drónokat, a cikázó elfogókat és a csatahajót mozgatja. A `Strike` az első ütközésnél elhasználja a lövedéket. A `Paint` négy lépésig villantja fel az eltalált gépet. Az életerőcsík szélessége `max(1, szélesség × HP / maxHP)`. A 32 pixeles csík sérüléskor, a főellenségcsík végig látszik.

A `BossDue` minden harmadik hullámban külön csatahajófázist indít. A `Phase` az életerőből választ nézetet és támadást. A következő hullám akkor indul, amikor az ellenfelek elfogytak, és a zsákmányt felvetted vagy elhagyta a képet. Az átengedett ellenfelek is sebzik a hajót. Szünetben a szimuláció, a háttér és az erősítők időzítői megállnak.

### Orbit 09 · Fegyverek és nézetváltás

| Gomb | Fegyver | Két lövés között | Sebzés találatonként |
| --- | --- | --- | --- |
| 1 | LASER | 140 ms | 1 |
| 2 | FAN | 320 ms | 1, öt széttartó lövedék |
| 3 | ION | 480 ms | 5 |

A `Fire` az indításkor eltárolja a fegyvert a lövedékben. Váltáskor az úton lévő lövedék sebzése és a hátralévő töltési idő megmarad. A `Formation` három hullámtípust ismétel. Az elsőben a drónok és elfogók lépcsőzetesen jönnek, a másodikban két elfogó és két gyors drón párban támad, a harmadikban négy életerős páncélos halad a kíséret előtt.

| Fázis | Nézet | Warden | Mantis |
| --- | --- | --- | --- |
| I · DECK | Felülről, űrháttér | 5 lövedék | 7 lövedék |
| II · FLANK | Oldalról, bolygóperem | 3 összetartó lövedék | 3 párhuzamos lövedék váltott sodródással |
| III · CHASE | Hátulról, perspektivikus folyosó | 7 lövedék váltott söpréssel | 7 keresztező lövedék |

A sortüzek közötti idő fázisonként 880, 620 és 460 ms. A Mantis gyorsabban járőrözik. A `Capital` és a `Fighter` külön alakot rajzol minden nézethez. A `ScreenX` és a `ScreenY` közösen vetíti a szereplőket, lövedékeket és robbanásokat. Az ütközésvizsgálat végig a pálya eredeti koordinátáival dolgozik. Váltáskor a lövedékek eltűnnek, és legalább 900 ms pajzsidő marad. A HUD helye és a toplista fájlformátuma változatlan.

A `Smoke` ellenőrzi a fegyvereket, a fázishatárokat és a támadási mintákat. A `BossRun` önálló, automatikusan célzó és védett tesztmenet mindkét főellenség ellen. Az ablakteszt a három fázist a `Boss1.png`, `Boss2.png` és `Boss3.png` fájlba menti. A próba nem ír a toplistába.

## Relay 11 · Sugárvetés és harc

A [Relay 11](../examples/engine2d/RaycasterDemo.sun) belső nézetű játékban két őrrobot védi az állomást. A középső teremben délre keresd az aranykulcsot. A második ajtó északkeletre van, a zöld kijárat az utolsó terem keleti falán. A két őr és a kulcs együtt 350 pontot ér.

Az őrök az első mozgásig, fordulásig vagy támadásig várnak. Ezalatt fegyvert választhatsz és megnézheted a térképet.

Célzás közben a nézet 1,3×-osra nagyít, a fordulás lelassul, és a sorozatlövések pontosabbak. A plazmapuskánál türkiz irányzék jelenik meg. Engedd el a gombot a normál nézethez. A penge közelharci fegyver marad.

A kibontott Windows-csomag gyökeréből indítsd. Az olvasási engedély az Orbit MIDI-zenéhez kell.

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\RaycasterDemo.sun
~~~

| Művelet | Irányítás |
| --- | --- |
| Előre, hátra és oldalazás | W/S vagy fel/le, A/D |
| Fordulás | Bal és jobb nyíl |
| Közeli tolóajtó | E vagy Space |
| Penge, pisztoly, plazmapuska | 1, 2, 3 |
| Célzás pisztollyal vagy plazmapuskával | Tartsd nyomva a jobb egérgombot vagy a Q-t |
| Támadás | Bal egérgomb, Ctrl vagy Enter |
| Zene és hangeffektek | M |
| Térkép, szünet, újrakezdés | N, P, R |
| Teljes képernyő, kilépés | F11 vagy Alt+Enter, Esc |

### Fegyverpozíció és célzás

A 600×332-es nézetben a célkereszt közepe (300, 166). A fegyverek normál helyzetben a 236. képsornál kezdődnek. A `Render` a 300×166-os belső pufferben számol, ezért a `Stamp` koordinátái a megjelenítéskor kétszereződnek.

| Helyzet álló játékosnál | Stamp (x, y, skála) | Nagyítás | Oldalirányú lengés járáskor |
| --- | --- | --- | --- |
| Alap, mindhárom fegyver | (170, 118, 3) | 1× | legfeljebb 4 belső pixel |
| Célzás lőfegyverrel | (118, 102, 4) | 1,3× | legfeljebb 1 belső pixel |

A `Play` 150 ms alatt emeli fel vagy engedi le a fegyvert. A visszarúgás lefelé tolja a képet. Az első lövés a célkeresztre megy. Folyamatos tüzeléskor a pisztoly 0,9°, a plazmapuska 1,8° eltéréssel lő felváltva jobbra és balra. Teljes célzásnál az eltérés nulla, a fordulási sebesség a felére csökken. A célzás az induló képernyőn is kipróbálható az őrök aktiválása nélkül.

### A sugárvető használata

A `std.console.ray` a Windows grafikus gazdáját használja. A játéklogika Sunlessben fut. A 300 oszlopos DDA, a padló és a mennyezet mintavétele, a felületek távolság és irány szerinti árnyalása és a 49 800 képpont mélységvizsgálata natív. Így a virtuális gép lépéskeretét elsősorban a játék állapotának frissítése fogyasztja.

~~~sunless
use std.console.ray as V

pub proc Row in [y:I32] read [line:Text] edit [] fx [console.write] out I32
pub proc Door in [id:I32 phase:I32] read [] edit [] fx [console.write] out I32
pub proc Free in [x:I32 y:I32] read [] edit [] fx [console.write] out I32
pub proc Cos in [angle:I32] read [] edit [] fx [console.write] out I32
pub proc Clear in [x:I32 y:I32 tx:I32 ty:I32] read [] edit [] fx [console.write] out I32
pub proc Aim in [x:I32 y:I32 angle:I32 tx:I32 ty:I32] read [] edit [] fx [console.write] out I32
pub proc View in [x:I32 y:I32 angle:I32] read [] edit [] fx [console.write] out I32
pub proc Scope in [x:I32 y:I32 angle:I32 zoom:I32 optic:I32] read [] edit [] fx [console.write] out I32
pub proc Billboard in [x:I32 y:I32 size:I32 flash:I32] read [art:Text] edit [] fx [console.write] out I32
pub proc Stamp in [x:I32 y:I32 scale:I32] read [art:Text] edit [] fx [console.write] out I32
pub proc Present in [map:I32] read [] edit [] fx [console.write] out I32
~~~

A szignatúrák a modul szerződését mutatják. A játékba csak a `use` sor kell.

- **Pálya.** A `Row` nulladik sora új térképet kezd, az ajtókat bezárja. Növekvő sorrendben adj meg azonos szélességű, 3–32 jegyű sorokat, legfeljebb 32-t. A 0 üres, az 1 tégla, a 2 fém, a 3 kijárat, a 4–9 ajtóazonosító. Az azonos számú panelek együtt mozognak. A térképen kívül fal van.
- **Egységek.** Egy cella 1000 egység. Az X jobbra, az Y lefelé nő. A szög tizedfokban értendő, a 0 kelet, a 900 dél. A `Cos` ezerszeres koszinuszt ad. A szinuszhoz használd a `(V.Cos [(sub 900 angle)] [] [])` hívást.
- **Ajtó.** A `Door` a cella X-középvonalán álló panelt +Y felé tolja. A 0 zárt, az 1000 teljesen nyitott. A `Panel` fél másodpercig nyit, 3,4 másodpercet vár, majd fél másodpercig zár. A nyílásban álló játékos vagy élő robot késlelteti a zárást.
- **Ütközés.** A `Free` 1-et ad, ha a 180 egység félméretű test elfér. Áthaladni csak teljesen nyitott ajtón lehet. A `Clear` 1-et ad szabad látóvonalnál. Az `Aim` a cél előre vetített távolságát adja egy egységgel növelve, ha látható, előttünk van és a célvonaltól legfeljebb 245 egységre esik. Különben 0-t ad. A `Target` a penge hatótávját 1420 egységre korlátozza. A két pozitív találat közül a közelebbi kap sebzést.
- **Optika.** A `Scope` a `View` helyett indít képkockát. A `zoom` százalékban értendő (100–140), az `optic` 0 vagy 1. Például a `(V.Scope [x y angle 130 1] [] [])` 1,3×-os nagyítást és áttetsző keretet kér. A vetítés a falakra, a padlóra, a mennyezetre és a világban álló sprite-okra egyformán hat. A `Stamp`, a térkép és a HUD képernyőmérete ettől független. A `Present` rajzolja a keretet. A következő `View` alaphelyzetből indul. A `Scope` siker esetén 1-et, érvénytelen bemenetnél -1-et ad.
- **Rajzolás.** A `G.Frame` után a `View` kezdi a képet. A `Billboard` talajra állított négyzet méretét világegységben várja. A negatív `flash` tárgyat jelöl, a nulla ellenfelet, a pozitív fehér találati villanást. Az átlátszó képpontok nem írják a mélységet. A `Stamp` képernyőn rögzített grafikát rajzol bal felső sarokkal és 1–16-szoros egész nagyítással. Mindkét hívás a megrajzolt képpontok számát adja.
- **Grafika.** Az `art` 256 ASCII karakter, 16×16 képpont sorfolytonosan, felülről lefelé. A 0 átlátszó, az 1–6 sötétkéktől fehérig, a 7–a bordótól sárgáig, a b–d türkiz árnyalatok, e lila, f zöld.
- **Megjelenítés.** A `Present` 600×332-re nagyítja a nézetet. Az 1 bekapcsolja a minitérképet. Ezután a `G.Rect` és a `D.Label` rajzolhat a maradék 68 pixel magas sávba. A `Row`, `Door`, `View` és `Present` sikerkódja 1. Hibás rajzolási hívásnál -1 érkezik.

Példa betöltött térképnél, az aktív képkockán belül, a `Render` eljárás mintájára.

~~~sunless
proc DrawScene in [x:I32 y:I32 angle:I32] read [robot:Text blade:Text] edit [] fx [console.write] out Bool
  do
    run scene:I32 := (V.View [x y angle] [] [])
    run guard:I32 := (V.Billboard [5200 5500 950 0] [robot] [])
    run hand:I32 := (V.Stamp [170 118 3] [blade] [])
    run done:I32 := (V.Present [1] [] [])
  give (and (eq scene 1) (and (ge guard 0) (and (ge hand 0) (eq done 1))))
end
~~~

## Nightfall · Jelenetek, platformfizika és részecskék

A [Nightfall](../examples/engine2d/PlatformerDemo.sun) három pályáján összesen kilenc kristályt gyűjthetsz össze. A sárga platformok magukkal visznek. Ugord át a piros őröket, és juss el a világító kapuig. A második pályán balra kell haladnod.

A **Space** indít, ugrik és a kapunál továbbléptet. Magasabb ugráshoz tartsd lenyomva. Az A/D vagy a vízszintes nyilak mozgatnak. A P szünetet tart vagy folytat. Az M a zenét és az effekteket kapcsolja. Vereség után az R az aktuális pályát indítja újra, győzelem után az elsőt. Az Esc kilép. Az F11 és az Alt+Enter teljes képernyőre vált és vissza.

A kibontott Windows-csomag gyökeréből futtasd. Az olvasási engedély az Orbit MIDI-zenéhez kell.

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\PlatformerDemo.sun
~~~

### Pályák és járőrök

| Pálya | Haladási irány | Mozgó platformok | Járőrök |
|---|---|---|---|
| 01 · Rooftops | Jobbra | Középső | Egy a talajon |
| 02 · West Wind | Balra | Alsó és felső | Egy a talajon és egy a kapunál |
| 03 · Skyline | Jobbra | Mindhárom, gyorsabb mozgással | Egy a talajon és egy a kapunál |

A `Game.level` 1-től számoz. A második pályán a ScreenX tükrözi a rajzolást, a bemenet előjele is megfordul. A fizika minden pályán ugyanabban a koordinátarendszerben működik.

A `Game.time` az aktív 8 ms-os lépéseket számolja. A Deck és a Guard közös háromszögjelből számítja a pozíciót. A mozgó platformra felülről lehet érkezni, alulról át lehet ugrani rajta. Ha a játékos rajta áll, a Step hozzáadja a platform két lépés közötti elmozdulását a vízszintes mozgáshoz. A járőrök a kijelölt szakasz két végén megfordulnak. A 18 × 14 képpontos ütköződobozuk érintése vereséget jelent.

~~~sun
use Platform as F

# Második pálya, három korábban megszerzett kristállyal
var g:F.Game := (F.Start 1 2 3)
let deckX:I32 := (F.Deck 2 1 (get g time))
let guardX:I32 := (F.Guard 2 (get g time) false)
set g := (F.Tick g 1 false false)
~~~

A koordináták ezredképpontban értendők. A Deck második argumentuma a platform sorszáma alulról (1–3). A Guard utolsó argumentuma a felső őrt választja ki. A `Game.bank` az előző pályák kristályait őrzi. Vereségkor csak az aktuális pálya kristályait kell újra összeszedni.

### Teljes képernyő

~~~sun
use std.console.gfx as G
pub proc ToggleFullscreen in [] read [] edit [] fx [console.write] out Bool
~~~

A beépített műveletet az első sikeres `G.Frame` után hívd. A `run changed:Bool := (G.ToggleFullscreen [] [] [])` egyszer vált módot. A false sikertelen váltást jelez. Az F11 és az Alt+Enter gyorsbillentyűt a gazda kezeli, ezeket a játékhurokban nem kell újra feldolgozni. Újabb váltáskor visszaáll az eredeti keret és ablakpozíció.

A 600 × 400-as kép a legközelebbi monitoron jelenik meg 3:2 arányban. A fekete sávokon az egérkoordináták −1 értéket adnak, a gombok inaktívak. A játékterületen a MouseX és MouseY már logikai koordináta. A kamera világkoordinátáinak kiszámításához add hozzá a kamera eltolását. A P billentyű kódja 80.

### Jelenetváltás és mozgás

A [Platform.sun](../examples/engine2d/Platform.sun) modul tiszta függvényei ablak nélkül tesztelhetők. A Game rekord tárolja a jelenetet, a játékos állapotát és a begyűjtött kristályokat. A `Scene` három gombja csak új lenyomáskor legyen igaz.

| mode | Jelenet | Átmenet |
|---|---|---|
| 0 | Title | Space indít |
| 1 | Playing | P szüneteltet, a tüske vagy az őr vereséget, a kapu pályateljesítést jelent |
| 2 | Paused | P folytat, a szimuláció és a részecskék állnak |
| 3 | GameOver | R az aktuális pályát indítja újra |
| 4 | Victory | A harmadik kapu után R új játékot indít |
| 5 | Cleared | Az első két kapu után Space indítja a következő pályát |

~~~sun
use Platform as F
use Particles as B

# A Session eljárásból kiemelt hívásminták
var g:F.Game := (F.Begin 0)
set g := (F.Scene g true false false)
set g := (F.Tick g 1 true true)
~~~

A Tick paraméterei a játékállapot, irány (−1, 0, 1), ugrás kezdete és az ugrógomb nyomva tartása. Egy lépés 8 ms. A hurok a Frame által mért időből legfeljebb 80 ms-ot dolgoz fel, a maradék részlépést megőrzi. Az ugrást csak talajon indítja. A Space felengedése korlátozza az emelkedési sebességet.

A 30 × 20-as pálya csempéi 20 × 20 képpontosak. A Tile eredménye 0 üres tér, 1 fal vagy platform, 2 tüske, 3 kapu, 4–6 kristály. A Step először vízszintesen, majd függőlegesen igazítja a 16 × 20-as ütköződobozt a csempeszélre. A pozíció ezredképpontban, a sebesség képpont/másodpercben értendő. A BuildStage a Tile függvényből pályaváltáskor készít rajzlistát. A kristályok 1, 2 és 4 értékű bitje megakadályozza a dupla pontozást. A kapu kristályok nélkül is működik.

### Részecskék és hang

A [Particles.sun](../examples/engine2d/Particles.sun) egyetlen Burst rekordból számolja az egyes részecskék pályáját. A Draw előtt kapcsold be a kamerát a széleken kilógó téglalapok levágásához.

~~~sun
run camera:Unit := (D.Camera [0 0] [] [])
var burst:B.Burst := (B.Emit 120 200 2)
set burst := (B.Age burst 16)
run flash:Unit := (B.Draw [burst] [] [])
~~~

A D a std.console.draw rövidítése. Az Emit első két argumentuma a hely képpontban. A harmadik a típus (0 kikapcsolt, 1 por, 2 szikra, 3 robbanás). Az Age ezredmásodperceket fogad. A játék külön tárolja a port és a szikrákat. A zene ismétlődő MIDI, az ugrás, a kristály, a sérülés és a kapu eltérő Tone hangot kap.

## WorldDemo · Ütközés és útjelző

A [WorldDemo](../examples/engine2d/WorldDemo.sun) 1024 × 768 képpontos pályáján a WASD vagy a nyilak mozgatják a rókát. A róka a tábla mellett indul. A **Space** megmutatja az útirányokat, újabb lenyomásra vagy távolodásra a buborék eltűnik. A fák, kövek és a tábla megállítják a rókát. A folyón csak a keleti hídon lehet átkelni. Az Esc kilép. A kibontott Windows-csomag gyökeréből futtasd.

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\WorldDemo.sun
~~~

A mozgás és a rajzolás ugyanazt a 32 × 24-es, sorfolytonos world.map fájlt olvassa. A szabályok a WorldDemo Sunless-forrásában vannak.

| Csempekód | Viselkedés |
|---|---|
| 0–3, 6, 8–12 | Járható fű, virág, gomba és út |
| 4, 5, 7 | Fa, kő és útjelző tábla, mindhárom akadály |
| 13–16 | Víz, part és tavirózsa, nem járható |
| 17 | Járható híd |

A Fits a 32 × 32-es karakteren belüli 24 × 24-es téglalap négy sarkát vizsgálja (balról 4, felülről 8 képpont). A Walk előbb az X, majd az Y tengely mentén lép. Ütközéskor a róka az akadály szélén áll meg, a másik tengely mentén tovább csúszhat. Az időlépés maximum 80 ms, így a legnagyobb elmozdulás 14,4 képpont, kisebb egy csempénél.

A Nearby a karakter középpontjának négy oldalszomszédjában keres táblát. A Reading csak új gombnyomásra vált állapotot. A Bubble a kamera helyzetét kivonva rajzolja a szöveget a róka fölé.

## Kamera, képkockák és csempetérkép · M8.7

~~~sun
use std.console.draw as D

pub proc Camera in [x:I32 y:I32] read [] edit [] fx [console.write] out Unit
pub proc HudRect in [x:I32 y:I32 w:I32 h:I32 rgb:I32] read [] edit [] fx [console.write] out Unit
pub proc Region in [x:I32 y:I32 w:I32 h:I32 sx:I32 sy:I32 sw:I32 sh:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit
pub proc Tilemap in [x:I32 y:I32 cols:I32 rows:I32 tw:I32 th:I32 dw:I32 dh:I32 width:U64 height:U64] read [pixels:Bytes ids:Bytes] edit [] fx [console.write] out Unit
~~~

- A `Camera` az ablak bal felső sarkának világkoordinátáját állítja be. A `G.Rect`, `D.Sprite`, `D.Region` és `D.Tilemap` a kamera pozícióját levonja a célpontból. A beállítás a következő képkockákon is megmarad. A `Camera [0 0]` visszavisz az origóhoz. Az első kamerahívás után a motor a kilógó téglalapot és sprite-ot a 600 × 400-as ablakhoz vágja. A `Region` és a `Tilemap` mindig vág.
- A `HudRect` és a `Label` képernyő-koordinátákat használ. A HUD hátterének teljesen el kell férnie az ablakban. A HUD-ot rajzold utoljára.
- A `Region` az (sx, sy) ponttól sw × sh forrásképpontot nagyít vagy kicsinyít az (x, y) ponttól kezdődő w × h célba. A teljes forrásterületnek a képen belül kell lennie. A méretek pozitívak. A mintavétel a legközelebbi képpontot használja.
- A `Tilemap` a (x, y) ponttól rajzol. A kép mindkét mérete osztható legyen a megfelelő forráscsempe-mérettel (tw, th). A célcsempe dw × dh képpont. Az ids puffer pontosan cols × rows bájt, sorfolytonos, bal felül kezdődik. A nulla az első csempe. A motor csak a látható cellák azonosítóit olvassa. A képen kívülre mutató látható azonosító rajzolási hibát okoz.
- A pixels puffer mindkét hívásnál a teljes kép nyers RGBA8 tartalma. A demó a fejléc ellenőrzése után a `B.Slice 28 32768 data` hívással nyeri ki a 128 × 64-es képet. A 8 MiB-os korlát és az olvasási jogosultság változatlan.

A következő példa a játékhurokban, a `G.Frame` után használható. A sheet és a cells a betöltött képpontok és a térkép, a pose értéke 0–3.

~~~sun
run camera:Unit := (D.Camera [196 164] [] [])
run land:Unit := (D.Tilemap [0 0 32 24 16 16 32 32 128 64] [sheet cells] [])
run fox:Unit := (D.Region [480 368 32 32 (mul pose 16) 48 16 16 128 64] [sheet] [])
run panel:Unit := (D.HudRect [0 0 600 40 1586241] [] [])
let title:Text := "MOSSVALE"
run name:Unit := (D.Label [16 12 6086875] [title] [])
~~~

A Windows x64 csomag gyökeréből indítható. A hosszabb interaktív futáshoz a példa megemeli a VM utasításkeretét.

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write run examples\engine2d\Arena.sun
~~~

Az arany labda a két oldalfalról, a felső falról és az ütő tetejéről pattan vissza. A felső számláló találatonként egy ponttal nő. Ha a labda eléri a pálya alját, a játék megáll, és középen megjelenik az eredmény. Az **R** bármikor új kört indít nulla ponttal. A türkiz ütőt a nyilak vagy a WASD mozgatják. A bal egérgombot lenyomva tartva az ütő a kurzort követi. A Space és a jobb egérgomb gyorsít. Az Esc és az ablak bezárása befejezi a futást.

## Többszólamú hang · std.console.audio

A GDI-képes Windows-futtatóban a hang ablak nélkül is működik. A `--allow console.write` engedély mellett csak a fájl beolvasásához kell a `--allow-read` és az `fs.read` hatás.

~~~sun
use std.console.audio as A

pub proc Load in [slot:I32] read [data:Bytes] edit [] fx [console.write] out Bool
pub proc Play in [slot:I32 volume:I32] read [] edit [] fx [console.write] out Bool
pub proc Stop in [slot:I32] read [] edit [] fx [console.write] out Bool
pub proc Unload in [slot:I32] read [] edit [] fx [console.write] out Bool
~~~

| Hívás | Viselkedés |
|---|---|
| `A.Load [slot] [data] []` | A 0–7 közötti helyre dekódolja a kölcsönzött bájtokat. Sikeres csere leállítja a korábbi minta szólamait. Hiba esetén a régi minta megmarad. |
| `A.Play [slot volume] [] []` | Önálló lejátszást indít 0–100 százalékos hangerővel. Ugyanaz a minta többször is szólhat egyszerre. |
| `A.Stop [slot] [] []` | Leállítja a minta összes szólamát. A minta újra indítható. |
| `A.Unload [slot] [] []` | Leállítja a szólamokat és felszabadítja a mintát. |

A támogatott mintavételezett formátumok az előjel nélküli 8 bites vagy előjeles 16/24/32 bites egész PCM WAV és az egyfolyamos Ogg Vorbis. Mindkettő lehet monó vagy sztereó, 8–192 kHz mintavétellel. A fájl és a dekódolt 16 bites PCM mérete külön-külön legfeljebb 8 MiB mintánként. A betöltés szinkron, ezért a játékhurok előtt végezd.

Az [AudioDemo](../examples/engine2d/AudioDemo.sun) mintájára a betöltés és a lejátszás külön lépés.

~~~sun
use std.fs as Fs
use std.console.audio as A

proc Bell in [] read [] edit [] fx [fs.read console.write] out Result<Bool,IoError>
  do
    try buf:Bytes := (Fs.ReadAll ["bell.wav" 8388608] [] [])
    run loaded:Bool := (A.Load [0] [buf] [])
    when (not loaded) do return (tag Result<Bool,IoError> Ok false) end
    run started:Bool := (A.Play [0 70] [] [])
  give (tag Result<Bool,IoError> Ok started)
end
~~~

A program maradjon futásban a lejátszás idejére. A `Play` és a `Tone` együtt nyolc szólamot használhat. Ha minden szólam foglalt, az új kérés false értékkel tér vissza, a többi hang folytatódik. A WinMM keverő 44,1 kHz-es, 16 bites sztereó jelet ad ki. A MIDI-szólamok összegzésekor és a végső sztereó kimeneten is lágy határoló működik. A 16 384 alatti abszolút mintaszinteket változatlanul hagyja, fölötte fokozatosan közelít a 30 000-es határhoz.

### M9.2b · Hangváltás és ismétlés

A [Sound.sun](../examples/engine2d/Sound.sun) modulban a `Start` a játék eredeti zenei hangerejét tárolja. A `Draw` képkockánként egyszer fut, a HUD után. Az M (77) lenyomásakor egyszer vált, a billentyű nyomva tartása nem ismétel. A panel a menetek között is megmarad. A Relay 11 térképe az N (78) gombbal kapcsolható.

Az [Ember Vale](../examples/engine2d/audio/ember_vale.mid) öt sávja a tempót, a klarinétdallamot, a vonóskíséretet, a csellóbasszust és a 10. csatorna dobjait tárolja. A 32 négynegyedes ütem 120 BPM mellett 64 másodperc. A `py -3 tools/ember_vale.py --check` bájtonként ellenőrzi a generált zenét. A kapcsoló nélkül csak új fájlt hoz létre.

A keverő hat 10 ms-os WinMM-puffert tölt elő. A teljes hangerőváltás 200 kimeneti mintán át tart, a betöltött hangok elejét és végét legfeljebb 5 ms-os átmenet simítja. Leállításkor a motor a következő 200 mintából lecsengést készít, így a fájl memóriája azonnal felszabadítható. A MIDI-szintetizátor külön kezeli a szólamcsere és az egymást elnémító dobok lecsengését.

## Ismétlődő háttérzene és hangerő · M8.5

~~~sun
pub proc Loop in [slot:I32] read [] edit [] fx [console.write] out Bool
pub proc StopMusic in [] read [] edit [] fx [console.write] out Bool
pub proc MusicVolume in [percent:I32] read [] edit [] fx [console.write] out Bool
pub proc SfxVolume in [percent:I32] read [] edit [] fx [console.write] out Bool
~~~

A `Loop` az elejétől ismétli a kiválasztott MIDI-, WAV- vagy Ogg Vorbis-mintát egy külön zenecsatornán. Újabb sikeres hívás leváltja a zenét. Hibás vagy üres hely esetén a régi zene folytatódik. A `StopMusic` csak a zenét állítja le. A `Stop`, az `Unload` és a sikeres újratöltés az adott hely zenéjét és effektjeit egyaránt leállítja.

A `MusicVolume` a zenét, az `SfxVolume` a nyolc `Play` és `Tone` szólamot szabályozza, lejátszás közben is. Mindkét érték kezdetben 100. A 0 némít, a lejátszási idő tovább halad. A 0–100 tartományon kívüli érték false eredményt ad és a korábbi beállítás marad érvényben. A `Play` saját hangereje az effektek közös szintjével szorzódik.

Az [AudioDemo](../examples/engine2d/AudioDemo.sun) könyvtárát tartalmazó csomag gyökeréből futtasd.

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\AudioDemo.sun
~~~

A `Session` eljárásban a `Sample` a fenti `Fs.ReadAll` és `A.Load` hívást fogja össze. A zenét egyszer, a játékhurok előtt indítsd. A hangerőt a bal és jobb nyíllal, az effekteket a le és fel nyíllal állíthatod.

~~~sun
try song:Unit := (Sample [2 "orbit.mid"] [] [])
run gainM:Bool := (A.MusicVolume [55] [] [])
run gainS:Bool := (A.SfxVolume [80] [] [])
run playing:Bool := (A.Loop [2] [] [])
~~~

### MIDI-fájlok

Az `A.Load` a fájl fejlécéből ismeri fel a Standard MIDI File 0 és 1 formátumot. Legfeljebb 32 sávot és összesen 65 536 eseményt kezel. A fájl PPQN időosztást használhat, a tempóváltások és a futó státusz támogatottak. A 2-es formátum és a SMPTE időosztás nem támogatott.

A betöltéskor előállított 22 050 Hz-es, 16 bites monó PCM-re is érvényes a 8 MiB-os korlát, így egy MIDI-minta legfeljebb körülbelül 190 másodperc lehet. A zene az utolsó sáv végéig tart, a záró szünet is beleszámít az ismétlésbe.

### General MIDI hangszerek és dobok · M8.6

Az `A.Load` a MIDI-fájlból olvassa ki a hangszer- és dobválasztást. A `Loop` és a `Play` hívásai változatlanok. A beépített szintetizátor egy MIDI-fájlon belül 24 hangot kezel egyszerre. A 128 dallamhangszert és a 47 ütőhangot saját hullámformákból, felhangokból és zajból állítja elő. Nincs szükség SoundFontra vagy külső MIDI-eszközre.

A [GM1 kiosztás](https://www.midi.com.au/gm-1-soundset/) táblázatában a dallamhangszerek 1–128 között szerepelnek. A fájlban a **Program Change** adatbájtja 0–127. Az 1–9. és 11–16. csatornához külön program tartozik, kezdetben 0 (zongora). A programváltás a következő leütésektől érvényes. A már szóló hang megőrzi a korábbi hangszínt.

| Programbájt | Hangszercsalád | Programbájt | Hangszercsalád |
|---|---|---|---|
| 0–7 | Zongorák | 64–71 | Nádnyelves fúvósok |
| 8–15 | Hangolt ütősök | 72–79 | Fuvolák, sípok |
| 16–23 | Orgonák, harmonikák | 80–87 | Szintetizátor szólóhangok |
| 24–31 | Gitárok | 88–95 | Szintetizátor háttérhangok |
| 32–39 | Basszusok | 96–103 | Szintetizátoreffektek |
| 40–47 | Vonósok, hárfa, üstdob | 104–111 | Népzenei hangszerek |
| 48–55 | Együttesek, kórus | 112–119 | Ütőhangszerek |
| 56–63 | Rézfúvósok | 120–127 | Hanghatások |

A **10. csatornán** a hangszám választja ki a dobot (35–81). A sáv sorszáma tetszőleges. A programváltást és a tartományon kívüli dobhangokat a motor figyelmen kívül hagyja. A Note Off és a kitartópedál nem rövidíti meg a dob lecsengését. A lábcinek, a magas kongák, a sípok, a guirók, a cuicák és a triangulumok csoporton belül elnémítják egymást.

| MIDI-üzenet hexadecimálisan | Eredmény |
|---|---|
| `C0 0B` | Vibrafon az 1. csatornán |
| `C0 04` | Elektromos zongora az 1. csatornán |
| `C1 21` | Ujjal pengetett basszusgitár a 2. csatornán |
| `99 24 6A` | Lábdob (36) |
| `99 26 52` | Pergő (38) |
| `99 2E 42`, majd `99 2A 42` | Nyitott lábcin (46), majd zárt lábcin (42) |

Az [Orbit](../examples/engine2d/audio/orbit.mid) első sávja a tempót, a második a dallamot, a harmadik a basszust, a negyedik a dobokat tartalmazza. A `MusicVolume` a teljes ismétlődő zenét, a dobokat is szabályozza. A motor kezeli a leütési erősséget, a csatornahangerőt (CC7), a kitartópedált (CC64), az azonnali némítást (CC120) és a dallamhangok felengedését (CC123). A hangszínek szintetikus közelítések. A pitch bend, a SysEx és a további hangszínbankok jelenleg nem támogatottak.

## Egér és hang · std.console.media

A négy gazdahíváshoz a `console.write` hatás és a `--allow console.write` engedély kell. Az egér lekérdezése előtt először hívd a `G.Frame` műveletet. Nulla eredménynél lépj ki.

~~~sun
use std.console.media as M

pub proc MouseX in [] read [] edit [] fx [console.write] out I32
pub proc MouseY in [] read [] edit [] fx [console.write] out I32
pub proc Button in [button:I32] read [] edit [] fx [console.write] out Bool
pub proc Tone in [hz:I32 ms:I32] read [] edit [] fx [console.write] out Bool
~~~

A fenti sorok közül csak az importot kell a programba másolni.

| Hívás | Eredmény és korlátok |
| --- | --- |
| `M.MouseX`, `M.MouseY` | Az utolsó egérüzenet helye az ügyfélterület bal felső sarkától. X értéke 0–599, Y értéke 0–399. Érvénytelen helyzetben mindkettő −1. |
| `M.Button` | 1 a bal gomb, 2 a jobb gomb. Lenyomva true, más kódra false. A két gomb egyszerre is lekérdezhető. |
| `M.Tone` | 40–4000 Hz, 1–1000 ms, egész számok. A true a kérés átvételét jelzi. Érvénytelen paraméter, foglalt szólamok vagy sikertelen beküldés esetén false. |

A Frame dolgozza fel az egérüzeneteket. Fókuszvesztéskor és az ügyfélterület elhagyásakor a koordináták és a gombok állapota törlődik. A Button pillanatnyi állapotot ad. Kattintásonként egy hanghoz az előző képkocka állapotát is tárold.

~~~sun
proc Click in [wasDown:Bool] read [] edit [] fx [console.write] out Bool
  do
    run x:I32 := (M.MouseX [] [] [])
    run y:I32 := (M.MouseY [] [] [])
    run left:Bool := (M.Button [1] [] [])
    run right:Bool := (M.Button [2] [] [])
    when (and (and left (not wasDown)) (and (ge x 0) (ge y 0))) do
      run queued:Bool := (M.Tone [(if right 440 880) 95] [] [])
    end
  give left
end
~~~

Az első hívásnál a wasDown értéke false, a következőknél a Click előző eredménye. A hang előállítása és az aszinkron WinMM-lejátszás külön szálon fut. Hangeszköz nélkül a kérés átvétele után is maradhat csendben a játék.

Az [Arena](../examples/engine2d/Arena.sun) ütőtalálatkor 880 Hz-es, 95 ms-os hangot, falról pattanáskor 440 Hz-es, 45 ms-os hangot, a labda elvesztésekor 165 Hz-es, 280 ms-os hangot kér. Ugyanabban a lépésben a labdavesztés vagy az ütőtalálat elsőbbséget kap a falhanggal szemben. Az újraindítás és a végeredmény képernyője nem ismétli a hangokat.

## Sprite és felirat

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\SpriteDemo.sun
~~~

A [SpriteDemo](../examples/engine2d/SpriteDemo.sun) egyszer olvassa be a [ship.slas](../examples/engine2d/data/ship.slas) képet. A WASD mozgatja az űrhajót, a Space gyorsít, az Esc kilép. A felső sávban az aktuális állapot látható.

### Pontos szignatúrák

~~~sun
use std.console.draw as D

pub proc Sprite in [x:I32 y:I32 w:I32 h:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit
pub proc Label in [x:I32 y:I32 rgb:I32] read [message:Text] edit [] fx [console.write] out Unit
~~~

A két deklaráció a beépített modul felületét írja le. A programba csak az importot másold. A rajzolás a GDI-s `sunless.exe` alatt működik. A műveletek a már megnyitott ablak háttérpufferét módosítják. Az eredmény a következő `G.Frame` híváskor látható.

~~~sun
proc Paint in [x:I32 y:I32 fast:Bool] read [ship:Bytes] edit [] fx [console.write] out Unit
  do
    let status:Text := (if fast "TURBÓ" "UTAZÁS")
    run icon:Unit := (D.Sprite [x y 64 64 16 16] [ship] [])
    run label:Unit := (D.Label [14 10 16777215] [status] [])
  give unit
end
~~~

- **Sprite** – Az első négy argumentum a cél bal felső sarka és mérete. Kamerahívás előtt a teljes téglalap férjen a 600 × 400-as képbe. A további két argumentum a forrás szélessége és magassága. Mind a négy méret pozitív. A kölcsönzött puffer pontosan `width × height × 4` bájt, legfeljebb 8 MiB. A sorok felülről lefelé, a pixelek balról jobbra követik egymást, kitöltés nélkül. Csatornasorrend R, G, B, A. Minden csatorna 0–255. Az alfát a gazda szorozza be a színcsatornákba.
- **Label** – Az x, y az ablakon belüli bal felső pont, az rgb a Rect színkódja. Egy sor UTF-8 szöveget fogad, legfeljebb 8192 bájtot. A háttér átlátszó, a szélen túlnyúló szöveg levágódik. Változó felirat előtt rajzold újra a hátteret.
- **SLAS v1** – A demó 16 × 16 pixeles fájlt vár. A 16 bájtos fejlécben a verzió 1, a típus 2, a jelzők nullák, az adatmező hossza 1036 bájt, az azonosító nem nulla. Az `RGBA` jelölést két 32 bites little-endian méret követi. A `B.Slice 28 1024 data` adja a nyers képet. Fájlbetöltéshez a `fs.read` hatás és a `--allow-read` könyvtárengedély is kell. A rajzolás önmagában nem igényel fájlhozzáférést.

## Ablak, bemenet és téglalap

Importáld a `use std.console.gfx as G` modult. Mindhárom művelet `proc`, a hívó hatása `fx [console.write]`. Minden bemeneti szám I32. A koordináták képpontok, az origó a bal felső sarok, Y lefelé nő.

| Hívás | Eredmény | Működés |
| --- | --- | --- |
| `run ms:I32 := (G.Frame [] [] [])` | I32 | Először 600 × 400-as ablakot nyit és sötét hátteret mutat. Utána az elkészült puffert jeleníti meg. Feldolgozza az üzeneteket és az eltelt ezredmásodperceket adja vissza. Bezáráskor 0. |
| `run held:Bool := (G.Down [37] [] [])` | Bool | A legutóbbi üzenetfeldolgozás szerinti állapot. Fókuszvesztéskor törlődik. Ismeretlen kódra false. |
| `run fill:Unit := (G.Rect [0 0 600 400 1120046] [] [])` | Unit | Kitöltött téglalapot rajzol a háttérpufferbe. A paraméterek sorrendje x, y, szélesség, magasság, RGB. |

A szín 0 és 16777215 közötti egész, értéke vörös × 65536 + zöld × 256 + kék. A méret legyen pozitív, kamerahívás előtt a téglalap férjen a képre. Ablak nélküli rajzolás vagy hibás határ esetén a VM hibát jelez.

| Billentyű | Bal | Fel | Jobb | Le | W | A | S | D | Space | R | P | Esc | M | N |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Kód | 37 | 38 | 39 | 40 | 87 | 65 | 83 | 68 | 32 | 82 | 80 | 27 | 77 | 78 |

## Hurok

1. Hívd a Frame műveletet. Nulla esetén lépj ki. A QPC-alapú ütemezés célja 60 kép/s. A dt terheléskor megnőhet.
2. Olvasd a gombokat. A gyors R- és Esc-leütést a gazda egy képkockára megőrzi. Az Esc kezeléséről a program dönt.
3. Frissítsd az állapotot. Az Arena ezredképpontban tárolja a pozíciót, ezért a képpont/másodperc sebességet a dt ezredmásodperceivel szorozza. A fizika legfeljebb 100 ms-ot dolgoz fel lépésenként.
4. Rajzold meg a teljes hátteret és az objektumokat. A következő Frame egyetlen BitBlt művelettel mutatja meg a képet. Kilépéskor a gazda felszabadítja az erőforrásokat.

A [forrásban](../examples/engine2d/Arena.sun) a Smoke a pályahatárokat, a Rally az ütközést, a pontozást és az újraindítást teszteli ablak nélkül. A Timed 60 képkockán át kirajzolja a találatot, a végeredményt és az új kört, majd visszaadja az összidőt. Az új modul nem ír billentyűfájlt. A [Pulse](../demos/gdi/Pulse.sun) régi std.console.Write parancsai továbbra is használhatók külön hurokban. A GFX_CLS töröl, a GFX_COL színt választ, a GFX_BOX rácsmezőt rajzol, a GFX_SHOW megjelenít és 90 ms-ot vár.

## Arena · ütközési szabályok

A Play kiszámítja, mikor keresztezi a labda alsó éle az ütő tetejét. A vízszintes átfedést mindkét test ütközéskori helyzetével vizsgálja, ezredképpontban, mikroszekundumos időfelbontással. Csak lefelé mozgó labda szerez pontot. A visszaverődés a képkockából hátralévő időt is figyelembe veszi. Az ütő felső korlátja 48 képpont, hogy a labdának maradjon helye a visszapattanáshoz.

A Tick megőrzi a lezárt kör állapotát. Az R lenyomásának elején egyszer állítja vissza a kezdőpozíciókat és a pontszámot. További újraindításhoz engedd fel, majd nyomd le ismét.
