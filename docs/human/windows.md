[**SUNLESS_AI_PROMPT.md – másolható játékfejlesztői puska**](../../SUNLESS_AI_PROMPT.md)

# Sunless M11.0 · Windows x64

## M11.0 · Sunless Apps

Indítsd el a `sunlessapps.exe` fájlt a kicsomagolt mappából. A **Star Catcher** játékban a Space után a nyilakkal kell öt csillagot elkapni. A **Neon Arena** ütőjét a WASD, a nyilak vagy a bal egérgombbal húzás mozgatja.

- Másolj egy önálló, `pub proc Main` belépési ponttal rendelkező `.sun` fájlt a program melletti `sunapps/` mappába. A lista frissítéséhez nyomj **R**-t.
- Kattintással vagy ↑/↓ nyilakkal választhatsz. A **C** ellenőrzi a forrást futtatás nélkül. Az **Enter**, a dupla kattintás vagy az **1–9** elindítja a játékot. Az **Esc** bezárja az indítót.
- A fájl elején megadható a `# Title: A játék címe` és a `# Description: Rövid útmutató`. A Windows CLI a kezdő `// Title:` és `// Description:` sorokat is elfogadja. A megjegyzések nem adnak jogosultságot.
- Csak megbízható kódot indíts. A futás korlátlan lépésszámot, konzol- és grafikus hozzáférést, valamint a teljes `sunapps/` mappára olvasási jogot kap. Írási jogot nem kap. A hibák röviden a felületen, részletesen az `error/log_YYYY-MM-DD.log` fájlban jelennek meg.

```powershell
.\sunlessapps.exe
.\sunless.exe check sunapps\StarCatcher.sun
.\sunless.exe --steps 0 --allow console.write --allow-read sunapps run sunapps\StarCatcher.sun
```

A `std.fs.ListDir` a megadott mappa közvetlen, közönséges fájljainak nevét adja vissza UTF-8 bájtsorrendben. A `"."` az engedélyezett gyökér. Almappához például `"data/images"` használható. A linkek és könyvtárak kimaradnak. Legfeljebb 65 536 név és 8 MiB névadat kérhető, a VM memóriakeretén belül. A `std.fs.NameAt` nullától indexel. Mindkét művelethez `fx [fs.read]` kell. Jogosultság nélkül `SL-F002`, hibás útvonal vagy index esetén `Err` az eredmény.

A `run` és az `exec` alapkerete 1 000 000 VM-utasítás. A `--steps 0` kikapcsolja az utasításlimitet, így a játék időkorlát nélkül folytatható. Csak megbízható kódhoz használd, mert egy végtelen ciklust ilyenkor kézzel kell leállítani. Véges kerethez adj meg 1 és 18446744073709551615 közötti egész számot, például `--steps 50000000000`. A memória-, verem- és fájlhozzáférési korlátok változatlanok. A `--compiler-budget` külön kapcsoló, a `--steps` mellett nem használható. Súgó: `.\sunless.exe --help`.

## M10.5 · Pontfények vetett árnyékai

Az AZARISZ 3D-ben az oltár, a kincsesláda, a játékos és a mozgó varázslatok külön árnyékot vetnek a környező tárgyakról. A fényforrás és az árnyékvető elmozdulása is módosítja az árnyékot. Ha egy akadály eltakarja az egyik fényt, a többi továbbra is megvilágíthatja ugyanazt a felületet.

A `std.console.draw` meglévő hívásaival a rajzolási sorrend dönti el, melyik pontfény vet árnyékot.

1. `Begin3D` után add meg az árnyékot vető fényeket a `PointLight3D [x y z radius rgb percent]` hívással. Összesen legfeljebb nyolc pontfény használható. A sugár pozitív, az RGB 24 bites, az erősség 0–400%.
2. `BeginShadow3D [centerX centerZ span dx dz]` után egyszer rajzold meg az árnyékvetőket. A nap 768×768-as térképe és a pontfényenkénti hat 128×128-as mélységtérkép ugyanazt a geometriát használja. A pontfények hatótávolságát a sugár adja meg, a nap térképének mérete nem korlátozza őket.
3. `EndShadow3D []` után adhatsz hozzá árnyék nélküli pontfényeket. Rajzold meg a látható terepet, tárgyakat és szereplőket. A fényt körülvevő világító burkot csak ebben a lépésben rajzold ki, különben eltakarhatja a saját fényét.
4. A következő képkockán ismételd meg a lépéseket az aktuális pozíciókkal. A 128 alatti effektív alfa nem vet árnyékot.

Az AZARISZ 3D-ben az oltár türkiz fénye együtt mozog a lebegő kristállyal, a láda borostyánszínben világít. A fények a tárgy használatakor kialszanak. A harcos fénye a kaszttal, a támadással és a védekezéssel változik. Az ellenséges varázslatok mozgás közben megvilágítják a környezetüket.

A nap a romok, a szereplők és a fegyverek aktuális geometriájából vet árnyékot a dűnékre. A háttér és a HUD külön rajzolódik. Az indítóparancs változatlan.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
~~~

## M10.3 · UV-textúrázás az AZARISZ 3D-ben

A homokdűnéken a szél formálta barázdák a terepcellák határain át folytatódnak. Az oszlopok és a boltívek kőtömbjeinek mintáját a játék a homokkal együtt induláskor állítja elő. Mindkét 32×32-es RGBA8 textúra a zene nélküli módban is elérhető.

A `std.console.draw.TriUV` és a `QuadUV` a `Begin3D` mélységpufferét használja. Csúcsonként az X, Y, Z világkoordinátákat és az U, V textúrakoordinátákat add meg. A bal felső sarok (0, 0), az ismétlési periódus 1000 mindkét tengelyen. Az utolsó három bemenet a színárnyalat (fehér = 16777215), a szélesség és a magasság. A `read` paraméter pontosan szélesség × magasság × 4 bájt, legfeljebb 8 MiB. A nulla alfa a színt és a mélységet is érintetlenül hagyja. A részben átlátszó felületeket hátulról előre rajzold. A pontos aláírásokat a `--ai-guide` tartalmazza.

## M10.3 · Egércélzás és angol Options menü

Az **AZARISZ 3D** és a **Sanctum Terrain** aktív 3D nézetében az egér mozgatásával körbefordulhatsz és döntheted a kamerát. Fókuszvesztéskor a kurzor felszabadul. Az AZARISZ címképernyőjén, szünetben és menüben, valamint a 2D játékokban szabadon használhatod az egeret.

Az AZARISZ-ban az **Esc** megnyitja az Options menüt és megállítja a játékot. Újabb **Esc** visszavisz. Navigálj a nyilakkal és az Enterrel, vagy kattints a sorokra.

- **Mouse Aiming** alapból ON. Kikapcsolva is használhatod a nyilakat, a bal gombos támadást és a jobb gombos védekezést.
- **Key Bindings** alatt válassz műveletet, majd a *Press a key...* feliratnál nyomj betűt, számot, Space-t, Shiftet vagy Ctrl-t. Az M, P, Q és R foglalt. Ütközéskor a két művelet billentyűt cserél. A 11 beállítás kasztváltáskor megmarad, kilépéskor törlődik.
- **Music Volume / SFX Volume** 0–100% között, 10 százalékpontos lépésekben állítható. A két nyílra kattintva is módosíthatod a hangerőt. Az SFX beállításakor próbahang szól. Az M némítása elsőbbséget élvez.
- **Quit Game?** alatt a **Yes** kilép, a **No** visszavisz az Options menübe.

## M10.1 · AZARISZ 3D – Sivatagi romok

Az `examples/engine3d/Azarisz3D.sun` külső nézetes akció-RPG. A türkiz oltár egyszer feltölti az erőforrásaidat, az aranyláda 100 XP-t ad. Az oszlopsorok között haladj a lépcsős térre. A Kriptakirály életerejének második harmadában távolról támad, az utolsó harmadban felgyorsul.

~~~powershell
.\sunless.exe check examples\engine3d\Azarisz3D.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
~~~

A címképernyőn válassz kasztot az 1, 2, 3 billentyűvel vagy kattintással. Harcban ezek a gombok képességenként 20 manát használnak.

| Kaszt | 1 | 2 | 3 |
|---|---|---|---|
| Blader | Keresztvágás és erős vérzés | Pengepörgés | Vérszomj |
| Crosser | Három lézersugár | Lökés és kábítás | Mana- és pajzstöltés |
| Trapper | Ötlövetű sorozat | Lassító csapda | Hátraugrás és gyógyítás |

- **WASD** mozgat, a **nyilak** forgatják és döntik a kamerát. **F / Tab** célrögzítés, **E** interakció.
- **Space** ugrás, **Shift** kitérés 35 állóképességért. **Bal egér / Enter** háromlépcsős kombó. **Jobb egér / Q** az első 220 ms-ban hárít, utána blokkol. A Crosser visszaveri a sebzést.
- **M** négy hangállapot, **P** szünet, **R** kasztválasztás, **F11 / Alt+Enter** teljes képernyő, **Esc** Options.

A háttérben piramisok és dűnék, sodródó homokfüggönyök, két forgószél és a párába vesző ezüst torony látszik. A négy réteg külön kamerával mozog, a járható területet a dűneperem határolja.

Ha nincs hangmappa, az alábbi parancsokkal fájlolvasási engedély nélkül, hangeffektekkel játszhatsz. A buildhez válassz még nem létező kimeneti fájlt.

~~~powershell
.\sunless.exe build examples\engine3d\Azarisz3D.sun -o Azarisz3D.slb
.\sunless.exe --steps 0 --allow console.write exec Azarisz3D.slb NoMusic
~~~

## M10.0 · Sanctum Terrain

A `SanctumTerrain.sun` harc nélküli, szabadon bejárható 3D völgy. Kövesd a boltozat alatt futó ösvényt a fahídig, majd mássz fel a túlparti szentélyhez. A lebegő szigeteket repülő kamerával is körbejárhatod. A jelenetet a CPU rajzolja, OpenGL és külön grafikus könyvtár nélkül.

~~~powershell
.\sunless.exe check examples\engine3d\SanctumTerrain.sun
.\sunless.exe --steps 0 --allow console.write run examples\engine3d\SanctumTerrain.sun
~~~

| Vezérlés | Művelet |
|---|---|
| WASD | Mozgás a kamerához viszonyítva |
| Egér vagy ← → / ↑ ↓ | Forgatás és döntés |
| Space | Ugrás követőnézetben |
| C | Váltás a követőnézet és a repülő kamera között |
| Space / Ctrl | Emelkedés és süllyedés repülés közben |
| R / F11 / Esc | Alaphelyzet, teljes képernyő, kilépés |

A HUD a követett karakter vagy a szabad kamera koordinátáit és az alatta levő felszín magasságát centiméterben mutatja. A `--ai-guide` a `Begin3D`, `Tri3D` és `Quad3D` aláírását is tartalmazza.

## M9.5 · AZARISZ

Az `examples/engine2d/azarisz.sun` belső nézetes akció-RPG. A katakomba három termét két tolóajtó választja el. A térképen a türkiz pont egyszer használható gyógyító oltár, az arany pont 100 XP-t érő láda. Nyisd ki a keleti kaput, és győzd le a Kriptakirályt. A második fázisban távolról támad, az utolsó harmadban felgyorsul.

~~~powershell
.\sunless.exe check examples\engine2d\azarisz.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\azarisz.sun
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

## M9.4 · Natív rajzolás és AI-útmutató

A `std.console.draw` két új natív művelete a `Circle` és a `Line`. A Star Well mintában a csillagot két kitöltött kör, a csóváját egy vonal rajzolja. A `use std.console.draw as D` importtal a `G.Frame` után így rajzolhatsz egy aranyszínű gömböt a vonal végére.

~~~sun
run trail:Unit := (D.Line [270 160 300 200 11955018] [] [])
run ball:Unit := (D.Circle [300 200 12 16766032] [] [])
~~~

Másold a teljes promptblokkot a választott AI-nak, majd írd a végére a játékötletedet. A puska tartalmazza a Sunless szintaxisát, a 2D motor hívásait és a Star Well kezdőjátékot. A beépített változat a Markdown-fájl nélkül is elérhető.

~~~powershell
.\sunless.exe --ai-guide
.\sunless-vm.exe --ai-guide
~~~

A teljes promptot a csomag gyökeréből egy lépésben a vágólapra másolhatod PowerShellben.

~~~powershell
Get-Content -Raw -Encoding UTF8 .\SUNLESS_AI_PROMPT.md | Set-Clipboard
~~~

A játék kipróbálásához csak a `module Game` sorral kezdődő Sunless-kódot mentsd `Game.sun` néven a csomag gyökerébe. A Space indít, a két vízszintes nyíllal öt csillagot kell elkapnod. A P szünetet kapcsol, az R újrakezd, az Esc kilép.

~~~powershell
.\sunless.exe check Game.sun
.\sunless.exe --steps 0 --allow console.write run Game.sun
~~~

## M9.3 · Napi hibanapló

A `sunless.exe` és a `sunless-vm.exe` minden nem nulla kilépési kódú parancs után egy JSON-sort fűz az indítási könyvtárban lévő `error/log_YYYY-MM-DD.log` fájlhoz. A dátum és az idő helyi. A mappa az első hibánál jön létre. Sikeres parancs nem ír bele, akkor sem, ha az `exec` eredménye egy kezelt `Err` érték. A `run` esetén a `Main` nem nulla visszatérési értéke hibás kilépésnek számít.

~~~powershell
.\sunless.exe check examples\hello\src\App.sun
.\sunless.exe run examples\hello\src\App.sun
Get-Content -Encoding UTF8 ".\error\log_$(Get-Date -Format yyyy-MM-dd).log" -Tail 1 | ConvertFrom-Json | Format-List
.\sunless.exe --allow console.write run examples\hello\src\App.sun
~~~

A `check` fordít és ellenőriz, de nem futtatja a játékot, és nem hagy hátra bájtkódot. A második parancsból szándékosan hiányzik a konzoljog. A bejegyzésben a `PERMISSION_ERROR`, az `SL-F002` és a hiányzó `--allow console.write` látható. Az utolsó parancs már sikeres.

A `timestamp`, `command`, `argv` és `exit` az indítást rögzíti. A `category`, `code`, `message` és `hint` a hibát és a javítási javaslatot tartalmazza. Az `input` a megadott bemenet, a `source`, `line` és `column` az ismert forráshely. A `trace` a legbelső hívással kezdődik, és függvénynevet, utasításszámot (`pc`), sort és oszlopot ad meg. Önálló SLB-fájl esetén a forrás elérési útja nincs a bájtkódban. A nem ismert mezők értéke `null`, végrehajtás előtt a hívási lánc üres.

A gazda naplózása nem igényel `--allow-write` engedélyt, és nem ad írásjogot a programnak. Ha a naplóhely nem írható vagy nem biztonságos, az eredeti hibakimenet és kilépési kód megmarad. **A napló a teljes argumentumlistát tartalmazza.** Megosztás előtt töröld belőle a titkokat és a személyes útvonalakat. A naplókönyvtárat a Git figyelmen kívül hagyja.

## Ember Vale

Az [Ember Vale](../../examples/engine2d/SurvivorDemo.sun) túlélőjátékban a képességeid automatikusan elsülnek. Kezdetben csak a kardod van. Fordulj a közeledő ellenfelek felé, térj ki, majd menj közel a türkiz kristályokhoz. A felső XP-sáv megtelésekor a harc megáll, és három fejlesztés közül választhatsz.

A kibontott Windows-csomag gyökeréből indítsd. Az olvasási engedély az `ember_vale.mid` lejátszásához kell. A játék nem ír mentésfájlt.

Az Ember Vale saját, 64 másodperces d-moll zenéje folyamatosan ismétlődik. Az Ember Vale, az Orbit 09, a Nightfall és a Relay 11 játékban az **M** négy állapot között léptet. Induláskor mindkét hangcsatorna szól. Az első lenyomás után csak az effektek szólnak, a második után teljes a csend, a harmadik után csak a zene szól. A negyedik visszaállítja mindkettőt. A HUD mutatja a beállítást. A zene némítás közben is halad.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\SurvivorDemo.sun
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

## Sunless M9.1 · Windows x64

Az Orbit 09 felülnézetes űrlövölde. Törd át a drónok és elfogók hullámait, majd minden harmadik hullám végén küzdj meg a csatahajóval. A legjobb öt eredményt és az elért hullámot a játék megőrzi.

Az **1** a gyors lézer, a **2** az ötlövedékes szórófegyver, a **3** a lassabb, ötöt sebző ionágyú. A türkiz erősítő mindháromhoz két kísérőlézert ad. A fegyvereket tüzelés közben is válthatod.

A harmadik hullám végén Warden, a hatodik végén Mantis érkezik, utána felváltva térnek vissza. A hajótest kétharmadánál oldalnézetbe vált a játék, és jobbra tüzelsz. Az utolsó harmadban a kamera a hajód mögé kerül. A mozgás mindig a képernyő irányait követi.

A kibontott Windows-csomag gyökeréből futtasd. A csomag tartalmazza a mentési könyvtárat.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d --allow-write examples\engine2d\save run examples\engine2d\ShooterDemo.sun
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

A mentés helye `examples\engine2d\save\highscore.dat`. Ha a `SAVE UNAVAILABLE` felirat látszik, ellenőrizd a jogosultságokat, és őrizd meg a fájlt hibaelhárításhoz.

## Relay 11

A Relay 11 belső nézetű játékban két őrrobot védi az állomást. A középső teremben délre keresd az aranykulcsot. A második ajtó északkeletre van, a zöld kijárat az utolsó terem keleti falán. A két őr és a kulcs együtt 350 pontot ér.

Az őrök az első mozgásig, fordulásig vagy támadásig várnak. Ezalatt fegyvert választhatsz és megnézheted a térképet.

Célzás közben a nézet 1,3×-osra nagyít, a fordulás lelassul, és a sorozatlövések pontosabbak. A plazmapuskánál türkiz irányzék jelenik meg. Engedd el a gombot a normál nézethez. A penge közelharci fegyver marad.

A kibontott Windows-csomag gyökeréből indítsd. Az olvasási engedély az Orbit MIDI-zenéhez kell.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\RaycasterDemo.sun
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

A csomagban a `RaycasterDemo.png` a normál nézetet, a `RaycasterADS.png` a plazmapuska célzott nézetét mutatja. A játékhoz a grafikus `sunless.exe` kell.

## Nightfall

A [Nightfall](../../examples/engine2d/PlatformerDemo.sun) három pályáján összesen kilenc kristályt gyűjthetsz össze. A sárga platformok magukkal visznek. Ugord át a piros őröket, és juss el a világító kapuig. A második pályán balra kell haladnod.

A **Space** indít, ugrik és a kapunál továbbléptet. Magasabb ugráshoz tartsd lenyomva. Az A/D vagy a vízszintes nyilak mozgatnak. A P szünetet tart vagy folytat. Az M a zenét és az effekteket kapcsolja. Vereség után az R az aktuális pályát indítja újra, győzelem után az elsőt. Az Esc kilép. Az F11 és az Alt+Enter teljes képernyőre vált és vissza.

A kibontott Windows-csomag gyökeréből futtasd. Az olvasási engedély az Orbit MIDI-zenéhez kell.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\PlatformerDemo.sun
~~~

A [WorldDemo](../../examples/engine2d/WorldDemo.sun) 1024 × 768 képpontos pályáján a WASD vagy a nyilak mozgatják a rókát. A róka a tábla mellett indul. A **Space** megmutatja az útirányokat, újabb lenyomásra vagy távolodásra a buborék eltűnik. A fák, kövek és a tábla megállítják a rókát. A folyón csak a keleti hídon lehet átkelni. Az Esc kilép. A kibontott Windows-csomag gyökeréből futtasd.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\WorldDemo.sun
~~~

Az [AudioDemo](../../examples/engine2d/AudioDemo.sun) az Orbit című, négysávos MIDI-zenét ismétli. A vibrafont a második ütemben elektromos zongora váltja, a kíséretet basszusgitár és a 10. csatorna dobjai adják. A motor 128 General MIDI programot és 47 ütőhangot szintetizál külső hangminták nélkül. A **bal és jobb nyíl** a zene, a **le és fel nyíl** a hangeffektek hangerejét állítja. A két sáv mutatja az aktuális szinteket. Az **A** a WAV-mintát, az **S** az Ogg Vorbis-mintát, a **D** a szintetizált hangot indítja. A Space újra lejátssza az akkordot, az Esc kilép. A kibontott csomag gyökeréből futtasd.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\AudioDemo.sun
~~~

Az [Arena](../../examples/engine2d/Arena.sun) játékban a lefelé tartó labdát az ütő felső élével kell visszaütni. Minden találat egy pontot ér. Tartsd lenyomva a bal egérgombot az ütő irányításához, vagy használd a nyilakat és a WASD-t. A jobb gomb és a Space gyorsít, az **R** új kört indít, az Esc kilép. Az ütőtalálat, a falról pattanás és a labdavesztés külön hangot kap. A [motor referenciája](../engine_2d.md) bemutatja az időzítést és a billentyűkódokat.

~~~powershell
.\sunless.exe --steps 0 --allow console.write run examples\engine2d\Arena.sun
~~~

A [SpriteDemo](../../examples/engine2d/SpriteDemo.sun) az SLAS-fájlból betöltött űrhajót és az élő állapotfeliratot ugyanarra a háttérpufferre rajzolja. A WASD mozgat, a Space gyorsít, az Esc kilép. A projekt vagy a kibontott Windows-csomag gyökeréből futtasd.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\SpriteDemo.sun
~~~


A `sunless.exe` önálló fordító és futtató. Az EXE mellé csak a programod forrásfájljai és importjai szükségesek. A szabványos modulok felülete és a Sunless fordító az EXE része. A `sunless-vm.exe` továbbra is futtat már elkészült modulokat.

## Első futtatás

Nyiss PowerShellt a kibontott csomag gyökerében. Az alábbi példa új kimeneti fájlt igényel.

~~~powershell
.\sunless.exe --version
.\sunless.exe --allow console.write run examples\hello\src\App.sun
.\sunless.exe build examples\hello\src\App.sun -o hello.slb
.\sunless.exe verify hello.slb
.\sunless.exe --allow console.write exec hello.slb Main
~~~

A `run` kimenete `Sunless Engine`, a kilépési kód 0. A Main paraméter nélküli, I32 vagy `Result<Unit,IoError>` eredményű művelet legyen. A `--steps` a forrás futási keretét szabályozza. A `build` a `-o` kapcsoló nélkül az App.sun mellett hozza létre az App.slb fájlt. A cél szülőkönyvtárának már léteznie kell.

A build és run helyi, relatív bemeneti és kimeneti utakat fogad el. A parancssorban Windows-elválasztó is használható. A forrásból átadott fájlnevekhez továbbra is előre dőlő perjel kell. A csomagolt forrás felső korlátja 1 MiB, a bájtkódé 4 MiB, a gazda fájlműveleteié 8 MiB. A fordítás ideiglenes fájljai a Main előtt törlődnek.

## Grafikus példák

~~~powershell
.\sunless.exe --allow console.write run demos\gdi\Pulse.sun
.\sunless.exe --allow console.write run demos\gdi\Frame.sun
~~~

A Pulse közel három másodpercig villogó arcot rajzol egy 600 × 400 képpontos ablakban. A Frame egyetlen képkockát mutat, majd kilép. A `GFX_CLS`, `GFX_COL`, `GFX_BOX` és `GFX_SHOW` parancsokat a `std.console.Write` fogadja. A rács 30 oszlopból és 20 sorból áll, a bal felső mező koordinátája (0, 0). A `console.write` engedély nélkül a futás 5-ös kóddal leáll.

A nyílbillentyűk és a WASD az irányt állítják. Az első megjelenítéskor a GDI megpróbálja létrehozni a munkakönyvtárban a `.sunless_key` fájlt. Csak az adott folyamat által létrehozott fájlt frissíti, egyetlen U, D, L vagy R betűvel. Ha már van ilyen fájl, a rajzolás működik, de az irány mentése kimarad. Friss irányállapothoz használj üres munkakönyvtárat. Az Esc és az ablak bezárása a megjelenítéskor hibát jelez a programnak.

## Újraépítés

A teljes forrásfában MinGW-w64 GCC, windres és mingw32-make szükséges. MSYS2 UCRT64 alatt telepítsd a `mingw-w64-ucrt-x86_64-libvorbis` csomagot is. A fordító statikusan linkeli a libvorbisfile, libvorbis és libogg könyvtárakat. A `mingw32-make windows` mindkét futtatót GDI-támogatással építi. A letölthető csomagban a sunless.exe kezeli a grafikát, a külön tesztelt sunless-vm.exe konzolos változata pedig a GFX_ kezdetű szövegeket is kiírja.

~~~powershell
mingw32-make windows
.\sunless.exe build compiler_sun\Driver.sun -o cli_driver.slb
.\sunless.exe verify cli_driver.slb
Get-FileHash cli_driver.slb -Algorithm SHA256
~~~

Az elvárt SHA-256 érték `5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7`. A `py -3 tests\m7_host.py` parancs a külön Python-regressziós tesztet indítja. A `cli-x64.json` az önálló CLI eredményeit, a `windows-x64.json` a VM ellenőrzését rögzíti. A `SHA256SUMS.txt` a csomag fájljainak ellenőrzőösszegeit adja meg.

## Fájljogok

A gazda a `--allow-read` és `--allow-write` kapcsolókkal külön helyi könyvtárakat engedélyezhet. A Sunless-kód csak relatív nevet adhat át, például `képek/éj.bin`. Tilos az üres, a `.` és a `..` komponens, a kezdő perjel, a visszaperjel, a kettőspont, a meghajtójel és az UNC útvonal. Windows alatt a fenntartott eszköznevek, záró pontok és szóközök, illetve reparse pointok is tiltottak. A műveletenkénti mérethatár 8 MiB. A WriteAll meglévő fájlt nem cserél le.
