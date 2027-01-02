# M20.11 – Animált képességek és részecskék

Nyolc animált SLS-effektus használható világpontokon vagy mozgó csontokon. A fegyvernyomvonal 16 ms-onként mintázza a mozgást. [Útmutató](docs/roadmap/M20.11.md) · [Arcana bemutató](examples/Arcana.sun)

# M20.10 – Animációs idővonal

Az SLA1 idővonal hangokat, effekteket és találati zónákat időzít. A játék a képkockák között lezajlott eseményeket is sorrendben kapja meg. Állapotváltás előtt olvasd ki a függő jelzéseket. [Útmutató](docs/roadmap/M20.10.md) · [Impact bemutató](examples/Impact.sun)

# M20.9 – Animációs állapotgép

A karakterek nyolc animációs állapot között válthatnak. A motor kezeli a prioritást és a megszakítást, az új mozdulatot pedig az éppen látható pózból indítja. [Útmutató](docs/roadmap/M20.9.md) · [Vanguard bemutató](examples/Vanguard.sun)

# M20.8 – SLA1 animációk

Az SLA1 animáció egyetlen .sun fájlba ágyazható. Több karakter használhatja ugyanazt a klipet saját időzítéssel. A játék lekérdezheti a két képkocka között történt eseményeket. [Útmutató](docs/roadmap/M20.8.md) · [Spellcast bemutató](examples/Spellcast.sun)

# M20.7 – 2D csontvázanimáció

A karakterrészek 2D csontvázhoz rögzíthetők. A gyermekcsontok követik a szülő mozgását, a motor a kulcsképkockák között kiszámítja a helyzetet és az elfordulást. [Útmutató](docs/roadmap/M20.7.md) · [Clockwork bemutató](examples/Clockwork.sun)

# M20.6 – Összetett sprite-ok

Egy karakter 32 külön cserélhető részből épülhet fel. A testrészek, ruhák és fegyverek saját réteget, pozíciót és animációs képkockát kaphatnak. [Útmutató](docs/roadmap/M20.6.md) · [Wardrobe bemutató](examples/Wardrobe.sun)

# M20.5 – Sprite-atlaszok és animáció

Az SLS1 képkockáiból a motor automatikusan atlaszt készít. Minden képkockának saját időtartama és origója lehet. Az animáció ismétlődhet vagy megállhat az utolsó képkockán. [Útmutató](docs/roadmap/M20.5.md) · [AtlasFlight bemutató](examples/AtlasFlight.sun)

# M20.4 – Pixelgrafika

Az SLS1 színpalettákat, pixelsorokat, rétegeket és újrafelhasználható sablonokat kapott. A minták kivághatók, tükrözhetők, forgathatók és éles képpontokkal méretezhetők. [Útmutató](docs/roadmap/M20.4.md) · [PixelFox bemutató](examples/PixelFox.sun)

# M20.3 – Párhuzamos SLS1 képgenerálás

Az `R.DefineSpriteAsync` és az `R.OpenSpriteAsync` az M19 betöltőjét használja. A képek párhuzamosan, prioritás szerint, akár képkockánként 64 soros lépésekben készülnek. [Útmutató](docs/roadmap/M20.3.md) · [Napfogyatkozás bemutató](examples/SpriteStream.sun)

# M20.2 – Virtuális sprite-ok

A `R.DefineSprite` és az `R.OpenSprite` segítségével a képek közvetlenül a `.sun` fájlban tárolhatók. Az azonos képek közös textúrát használnak. [Útmutató](docs/roadmap/M20.2.md) · [Lámpás bemutató](examples/VirtualSprite.sun)

# M20.1 – SLS1

Az [SLS1 képformátum](docs/roadmap/M20.1.md) átlátszó RGBA8 sprite-okat és textúrákat készít szöveges rajzparancsokból. A `sls-check` ellenőrzi a méreteket és a munkakeretet, a `sls-rgba` kiírja a nyers képet. [Letölthető példa](examples/lantern.sls).

# M19.18 – [M19 kiadás és offline AI Help](docs/roadmap/M19.18.md)

- A `--ai-guide threads` a szálkeretet és a VM-ek elkülönítését mutatja be. A nyolc új témával együtt 23 útmutató érhető el. Az [API- és VM-referencia](docs/agent/m19-api.md) öt modul 60 műveletét foglalja össze. A teljes gazda-API 1.11.0, a bájtkód SLB4.
- A kibontott Windows–Linux x64 csomag ellenőrzéséhez futtasd a `python -B tools/check_m19.py --package` parancsot. Linuxon először `sh Sunless.sh --version`, majd `python3 -B tools/check_m19.py --package` szükséges.

A Windows-regresszió 124 próbája sikeres volt. Az önfordítás bájtra egyezett, hat képi profilban nulla képpont tért el. Az M19 Linux-próbák QEMU-ban futottak, a Windows-specifikus grafikus teszt kimaradt. A Linux grafikus demók és a Sunless Adventures külső próbája Xvfb alatt átmentek. A J4025 fizikai mérés az M19.16 eredménye.

# M19.17 – [Többszálú referenciademók](docs/roadmap/M19.17.md)

- Négy önálló példa mutatja be a párhuzamos számítást, a prioritásos betöltést, a csempés rajzolást és a fizikai ütközéseket. A kibontott csomagban a `python tools/thread_demos.py --threads 4` paranccsal indíthatók. A Sunless Adventures integrációs próbája külső játékfájllal fut.

# M19.16 – [Többszálú teljesítménymérés](docs/roadmap/M19.16.md)

- Az offline mérőprogram a hidegindítást, a betöltést, a p95 képidőt, a csúcsmemóriát és a gyorsulást méri. A [Windows-kontroll](docs/benchmarks/m19.16-windows.json) hét szálbeállítást és 7560 képkockát tartalmaz. A [Zorin OS 18.1 referenciamérés](docs/benchmarks/m19.16-zorin-j4025.json) 2160 képkockáján a J4025 két szálon 49,12-ről 30,10 ms-ra csökkentette a 3D rajzolás p95 idejét. A 2D és az árnyékos jelenet egy szálon volt gyorsabb.

# M19.15 – [Szál- és erőforrás-profilozó](docs/roadmap/M19.15.md)

- A `SUNLESS_PROFILE=json-v3` beállítással mérhető a szálankénti CPU-terhelés, a feladatok sorban állása és végrehajtása, a szinkronizáció, a rajzolás, a memória és a gyorsítótár használata. A [grafikus példa](examples/ProfilerDemo.sun) eredményét a [jelentésolvasó](tools/engine_profile.py) összesíti.

# M19.14 – [Párhuzamos animációk és részecskeeffektek](docs/roadmap/M19.14.md)

- Az API 1.11.0 új `std.console.motion` modulja kötegenként legfeljebb 4096 animációt és 16 384 részecskét számol ki. A főszál bemeneti sorrendben kapja vissza a képkockákat, az interpolált értékeket, a fordulópontokat és a lejáratokat. [Futtatható példa](examples/ParallelMotion.sun)

# M19.13 – [Párhuzamos NPC-döntések és navigáció](docs/roadmap/M19.13.md)

- Az API 1.10.0 egyszerre legfeljebb 128 NPC döntését és A* útvonalát számítja ki rögzített térképen. A [64 szereplős példa](examples/ParallelNavigation.sun) új akadálynál ellenőrzi a következő lépést és újratervez.

# M19.12 – [Párhuzamos fizikai számítások és ütközésvizsgálat](docs/roadmap/M19.12.md)

- Az API 1.9.0 új std.console.physics modulja független 2D és 3D dobozokat mozgat közös, statikus akadályok között.
- A motor térbeli előszűrés után a teljes mozgási útvonalat vizsgálja. Azonos találati időnél az eredeti akadálysorrend dönt.
- A [ParallelPhysics.sun](examples/ParallelPhysics.sun) 128 test eredményét ellenőrzi. A natív méréshez a `vm-slices --bench-physics` parancs használható.

# M19.11 – [Párhuzamos világítás és árnyékok](docs/roadmap/M19.11.md)

- A motor a napfény árnyéktérképét sávokra osztja, a pontfények árnyékait kockaoldalanként dolgozza fel.
- A megvilágított háromszögek kisebb képernyőterületen is kihasználják a párhuzamos rajzolást. A meglévő profilok és szálbeállítások megmaradtak.
- A [LanternPass.sun](examples/LanternPass.sun) mozgó fényforrást és színes ellenfényt mutat be. A méréshez a `vm-slices --bench-lighting` parancs használható.

# M19.10 – [Párhuzamos 3D raszterizálás](docs/roadmap/M19.10.md)

- A szoftveres rajzoló a modellgeometriát és az UV-koordinátákat párhuzamosan készíti elő, majd 64 × 64 mintás csempéken dolgozik.
- Egy csempe színét és mélységét ugyanaz a szál írja. A rajzolási sorrend, a textúrák átlátszósága és a 2D feliratok megmaradnak.
- A [TiledGates.sun](examples/TiledGates.sun) beágyazott 3D kapukkal mutatja be a működést. A méréshez a `vm-slices --bench-tiles3` parancs használható.

# M19.9 – [Párhuzamos 2D rajzolás](docs/roadmap/M19.9.md)

- A nagy 2D műveleteket a motor 64 × 64 képpontos csempékre bontja. A rétegek sorrendje és az alfa-keverés megmarad.
- A [TiledSky.sun](examples/TiledSky.sun) példa a meglévő szálbeállításokkal fut. A kis műveletek és a vonalak továbbra is egyszálúak.
- Az új képegyezési teszt a sorvégi kitöltést is ellenőrzi. A teljesítményt a `vm-slices --bench-tiles` méri.

# M19.8 – [Fokozatos erőforrás-betöltés](docs/roadmap/M19.8.md)

- Az API 1.8.0-val kérésenként megadható, mikor és milyen prioritással induljon az előtöltés.
- A StreamBudget korlátozza a memóriahasználatot, a lépések számát és az indításra szánt időt. A gyorsítótár először a legrégebben elengedett elemet üríti.
- A [Streaming.sun](examples/Streaming.sun) megmutatja a prioritások és a gyorsítótár használatát. A régi programok alapértelmezett működése változatlan.

# M19.7 – [Aszinkron erőforrás-kezelés](docs/roadmap/M19.7.md)

- Az API 1.7.0 a háttérben készíti elő a textúrákat, modelleket és bájtpuffereket.
- Az azonos kérések egyetlen foglalást használnak. A főszál dönt az aktiválásról, és minden kérés külön visszavonható.
- Az [AsyncResources.sun](examples/AsyncResources.sun) a betöltést egy párhuzamos számítással együtt mutatja be.

# M19.6 – [Párhuzamos feladatok egyetlen .sun fájlból](docs/roadmap/M19.6.md)

- Az API 1.6.0 Job, Async, Parallel és Await műveletekkel futtat elkülönített I32-számításokat.
- A Status, Cancel és Release kezeli az eredményeket, a hibákat és a feladatok élettartamát.
- A [futtatható példa](examples/ParallelDemo.sun) egyszálú módban is ugyanazokat az összegeket ellenőrzi.

# M19.5 · Elkülönített VM-kontextusok

A [vm-batch](docs/roadmap/M19.5.md) tiszta skaláris függvényeket futtat
a natív ütemezőn. A .sun nyelvi API változatlan. A Desktop továbbra is
M18.9 RC1 állapotban marad.

# M19.4 · Szálbiztonság

A [natív szinkronizációs réteg](docs/roadmap/M19.4.md) a szálkészletet
és az ütemezőt is kiszolgálja. A VM állapota továbbra is egyszálú.

# M19.3 · Natív feladatütemezés

A [feladatütemező](docs/roadmap/M19.3.md) az M19.2 szálkészletére épül.
A következő feladat az M19.4 szálbiztonsági réteg.

# M19.2 · Natív munkaszálak

Az [M19.2](docs/roadmap/M19.2.md) Windows és Linux alatt újrafelhasználható
munkaszálakat ad a natív motorhoz. A következő feladat az M19.3 ütemező.

# M19.1 · Sunless Engine

Elérhető a [CPU-felismerés és szálkeret](docs/roadmap/M19.1.md)
Windows és Linux alatt. A számítási munkaszálak az M19.2 részei.

# M18.9 · Sunless Desktop RC1

A [kiadásjelölt](docs/roadmap/M18.9.md) két UEFI-képet és offline
adatcserét tartalmaz. A normál, kis felbontású és USB-s QEMU-próba
sikerült. A fizikai J4025 és UHD 600 ellenőrzése nyitott.

# M18.1 · Grafikus kompozitor

A [Desktop kompozitora](docs/roadmap/M18.1.md) külön képfelületeket,
átlátszóságot, részleges frissítést és takarásvizsgálatot használ.
A teljes képes összehasonlítás 402 képet, az emulált Desktop-próba
gépenként tíz képet ellenőriz. Az M18.2 célja a párhuzamos,
elkülönített alkalmazások futtatása.

# M18.0 · Natív Desktop ablakkezelés

A [Desktop](docs/roadmap/M18.0.md) külön képen indul. A Ring 3
ablakkezelő fókuszt, takarási sorrendet, méretet és egérműveleteket kezel.
A négy grafikai minta közös képpufferre kerül. A teljes tesztsor 62
QEMU-indítást tartalmaz. Az M18.1 célja a kompozitor.

# M17.13 RC · Natív Console

Az [offline Console](docs/roadmap/M17.13.md) külön képként készül.
Az ellenőrzés hét Console-esetet és az előző 52 QEMU-indítást tartalmazza.
Az Alpine Linux és Windows alatt fordított Console-kép egyezik.
A J4025 és UHD 600 fizikai gép nincs ellenőrizve. A virtuális lemez,
a PIN-átadás és a bemenet QEMU-környezetet igényel. A referenciahardveres
elfogadásig a mérföldkő nyitott.

# M17.12 · Live rendszer és virtuális telepítés

A [telepítő](docs/roadmap/M17.12.md) csak eldobható QEMU-lemezre ír.
A 52 indításból nyolc a Live USB-t, a célvédelmet, a megszakítást,
a telepítést és a független indítást ellenőrzi. Fizikai telepítést
ez a mérföldkő nem támogat.

# M17.11 · Natív hangkezelés

A [PC-hangszóró](docs/roadmap/M17.11.md) egycsatornás, legfeljebb
500 ms-os jelzéseket támogat. Az SFX1 dekódolása Ring 3 folyamatban
történik. A 44 QEMU-indításból nyolc a hangkimenetet, a megszakítást,
a sérült rekordokat és a néma működést ellenőrzi.

# M17.10 · Natív Sunless VM

A [natív VM](docs/roadmap/M17.10.md) az asztali VM-mel egyező eredményt
ad a két ellenőrzött mintára. A 36 QEMU-próba a hibás modulokra, futási
korlátokra és lapok felszabadítására is kiterjed. Az első profil tiszta
skaláris műveleteket támogat. Következő tervezett lépés az M17.11 hangkezelés.

# M17.9 · Natív HAL

A [hardverabsztrakciós réteg](docs/roadmap/M17.9.md) a meglévő FrameHost,
FrameSource és WindowHost felülethez csatlakozik. A közös próbák a SaveFS
és a motor Save v1 formátumának együttműködését is ellenőrzik. A natív
tesztsor 23 QEMU-indítást és a statikus kernel függőségvizsgálatát tartalmazza.
Az M17.10 célja az első natív SLB4 minta végrehajtása.

# M17.8 · Feladatütemezés és folyamatelkülönítés

Az [egyetlen CPU-t használó ütemező](docs/roadmap/M17.8.md) három rögzített
folyamathelyet kezel. A QEMU-próbákban az x86-64 processzor jogosultsági
szintjei és a külön laptáblák védik a kernelt és a többi feladatot.
A következő ütemtervi pont az M17.9 natív hardverabsztrakció és C futtatási támogatás.

# M17.7 · Natív háttértár

A [mentési fájlrendszer](docs/roadmap/M17.7.md) két generációt tart fenn.
A 21 QEMU-indítás és a memórialemez 3591 megszakítási próbája sikerült.
A Windows és Alpine Linux fordítás azonos kernelt és indítóképet adott.
A következő ütemtervi pont az M17.8 ütemezés és hardveres elkülönítés.

# M17.6 · PCI és USB

A [natív eszközkezelés](docs/roadmap/M17.6.md) 15 QEMU-indításon ment át.
A két normál profil külön terhelési próbáján 90–90 alkalommal csatlakozott
és vált le a virtuális egér. A PCIe-vezérlő eltávolítását is ellenőriztük.
A következő ütemtervi pont az M17.7 háttértár és fájlrendszer.

# M17.5 · Natív bevitel

A [PS/2 bemutató](docs/roadmap/M17.5.md) megszakításokkal kezeli a billentyűzetet
és az egeret. A 13 QEMU-próba a korábbi statikus képeket és az új felületet is
ellenőrzi. Az M17.6 feladata a PCI- és USB-eszközök felismerése.

# M17.4 · Natív grafikus képkimenet

Az [első grafikus kernelkép](docs/roadmap/M17.4.md) tesztjei a QEMU
képernyőjét két különböző felbontásban vizsgálták. A tizenegy indítás
a várt eredményt adta. A soros v1 mód megmaradt, a grafikus átadás
[SUNBOOT v2](spec/native/boot-v2.md) formátumú. A képkimenet statikus.
Fizikai gépen nem történt indítás.

# M17.3 · Megszakítások és időzítők

A [natív óra és kivételkezelő](docs/roadmap/M17.3.md) mind a nyolc
QEMU-próbán a várt eredményt adta. Az egymillió ütemes szimuláció,
a Linux ASan és UBSan ellenőrzés és a Windows–Linux képazonosság is
sikerült. Egy CPU aktív, az idő a kézbesített IRQ0 ütemeket követi.
A következő cél a képpufferes megjelenítés.

# M17.2 · Fizikai és virtuális memória

A [memóriakezelő](docs/roadmap/M17.2.md) QEMU alatt mindkét profilon
végigfutott. A memóriahiány miatti visszagörgetést, lapvédelmet, őrlapot,
nullázást és a táblák visszaadását a kernel ellenőrzi. Az 50 000 műveletes
gazdaoldali teszt és a Linux ASan és UBSan ellenőrzés is átment.
A kernel egy CPU-n működik, általános megszakításkezelés még nincs.

# M17.1 · Első x86-64 kernelindítás

A [natív UEFI-tesztek](docs/roadmap/M17.1.md) mind a hét esetben a várt eredményt adták. Azonos Windows és Linux build, két RAM-profil, két CPU-konfiguráció, korlátozott újrapróbálkozás és hibás ELF, illetve SUNBOOT bemenetek. A Windows-regresszió 56 csoportja átment. A teszt virtuális gépen futott. Fizikai telepítés és grafikus natív rendszer még nincs.

# M17.0 · Natív operációs rendszer alapjai

Elkészült a [közös kernel terve](docs/roadmap/M17.0.md), a
[fenyegetési modell](docs/roadmap/M17.0-threats.md) és a
[SUNBOOT v1 adatformátum](spec/native/boot-v1.md). A fejlesztői gépen
futó ellenőrző tesztjei Windowson és virtuális Alpine Linuxon átmentek.
A Linux képfelületi regresszió normál és ASan + UBSan módban is sikeres.
Az M16.7 marad a futtatható csomag. Az M17.1 feladata az első
UEFI-indítás QEMU-ban. Fizikai gépen nem indult natív Sunless rendszer.

# M16.7 · Közös Windows és Linux indítócsomag

A [natív Linux menü és az SLM1 modellek](docs/roadmap/M16.7.md) mintája a [Beacon](sunapps/Beacon.sun). A Linux-verziót x86-64 virtuális gépen, X11 alatt ellenőriztük. A fizikai J4025 gépen még nem történt mérés.

# M16.6 · Választható OpenGL 3.3 Core Profile

A [grafikus Windows-futtató](docs/roadmap/M16.6.md) alapértelmezésben szoftveres. A --renderer opengl explicit Core-környezetet kér, a --renderer auto sikertelen indulásnál szoftveres módot választ. A megjelenítés és a rajzolási műveletek egy része GPU-n fut. A textúrázott, árnyékos és pontfényes 3D műveletek a CPU-n maradnak. RTX 3060-on mindhárom benchmark mindhárom módban elindult. Az UHD 600 OpenGL-próbája még nem történt meg.

# M16.5 · Igény szerint növekvő VM

A [--vm-unlimited](docs/roadmap/M16.5.md) a helyi run és exec parancsokhoz választható. A VM lépéskeret nélkül fut, az objektumtár és a hívási verem igény szerint növekszik. A kezelt alkalmazások, a fordító, a fájlkorlátok és a jogosultságok változatlanok. Az alapértelmezett korlátok külön kapcsoló nélkül érvényesek.

# M16.4 · Referenciahardver

Az [offline mérőeszköz](docs/roadmap/M16.4.md) elérhető Windows és Linux x64 rendszerre. A [Windows kontrollmérés](docs/benchmarks/m16.4-control.json) i5-14600KF gépen készült. A 2D p95 0,1542 ms, a 3D p95 3,0539 ms. A Linux-csomag virtuális Alpine gépen mind a hat kört és a jelentés ellenőrzését teljesítette. A [Zorin OS 18.1 gépen](docs/benchmarks/m16.4-zorin-j4025.json) J4025 és UHD 600 mellett 2160 képkockából egy sem lépte túl az időkeretet. Az M16.4 lezárult. A hivatalos referenciahardver a J4025 és az UHD 600. Zorin OS-en a saját mappába másolt fájl a `python3 Sunless-M16.4.pyz` paranccsal indítható. A megőrzendő eredmény a hardware-*.json.

# M16.3 · Math Mage

A Windows-csomag packages/MathMage.sunapp játékát a Telepített játékok felületről lehet telepíteni. A varázskörben négy művelet váltakozik, három választható nehézséggel. A T a stopper, a 30 másodperces cél és az időmérés nélküli mód között vált. A feladat időtúllépés után is megoldható. A save:0 őrzi a szintet, az időmérési módot és a válaszszámlálókat. A Család menüben a kiválasztott profil eredményei PIN-nel olvashatók. [Kezelés, mentés és tesztelés](docs/roadmap/M16.3.md).

# M16.2 · Helyi családi mód

Az F2 → Család felületen bekapcsolható a PIN-nel védett helyi játékkezelés. A jóváhagyás egy profil, egy telepítés és egy pontos kiadás kombinációjára szól. A profilok napi ideje és mentései külön maradnak. A [kezelési útmutató](docs/roadmap/M16.2.md) leírja az időfoglalást, az újraengedélyezést és az alkalmazáson kívüli korlátokat. Az új Windows-tesztek a tényleges leállítást, a párhuzamos indítás tiltását, a sérült állapotot és a leállítás utáni kijelzést is ellenőrzik. A saját fejlesztői eszközök és a rendszeróra felügyelete az operációs rendszer feladata.

# M16.1 · Offline játékkezelés

Az F2, a kontroller Start gombja és a Telepített játékok gomb nyitja meg a helyi SUNAPP1 kezelőt. A telepítés, az egyszeri jogosultság-jóváhagyás, a futásvezérlés, a frissítés és az eltávolítás az M14.4 tárát használja. A játék saját mentési helyeiről külön SUNSAVE1 másolat készíthető. A frissítés megőrzi a tárat, újratelepítés előtt exportálni kell a szükséges mentéseket. A Windows-kiadás a Fénylánc telepítőcsomagját is tartalmazza. [Használat és korlátok](docs/roadmap/M16.1.md).

# M16.0 · Teljes képernyős játékindító

A Windows-csomag sunlessconsole.exe programja közvetlenül a játéktárat nyitja meg. A sunlessapps.exe megtartja az ablakos alapbeállítást. A két nézet közös kódot, játéklistát és jogosultsági szabályokat használ. A [kezelési útmutató](docs/roadmap/M16.0.md) tartalmazza a tesztparancsokat. Az XInput ellenőrzése szimulált, a hardveres próba még nyitott.

# M15.5 · Helyi modellmérés

Az RTX 3060-on végzett mérésben a Qwen2.5-Coder 7B 8/18, a 14B 13/18 próbát oldott meg. Mind a 72 válasz ellenőrzését sikerült megismételni. A hat feladat, a javítási körök, a memória és a sebesség értelmezése a [mérési leírásban](docs/roadmap/M15.5.md) található. A méréshez helyi modellek szükségesek, a jelentés ellenőrzése és a regressziós tesztek modell nélkül is futnak.

# M15.4 · Helyben ellenőrizve

Az [M15.4](docs/roadmap/M15.4.md) szabályalapú magyar és angol kérésből lámpás, gyűjtő- vagy reflexjátékot készít. A brief és az ingest külön modellkapcsolat nélkül támogatja a külső szerző munkáját. A review újrafordít és tesztel. Az approve kizárólag az ellenőrzött csomag SHA-256 értékével és pontosan megadott console.write engedéllyel ment új fájlt. Telepítés és indítás külön történik. Az API 1.4.0, az SLB4 és a SUNAPP1 változatlan.

A 48 Windows-ellenőrzés és a 176 fájl ellenőrzése sikerült. A 11 új teszt Windowson és emulált Linuxon átment. A célzott ASan/UBSan futásban az első 10 teszt szerepelt. A négy mintaprojekt 32 próbája és a grafikus győzelem és újrakezdés ellenőrzése sikerült. Alapverzió e62d460.

# M15.3 · Helyben ellenőrizve

Az [M15.3](docs/roadmap/M15.3.md) a tools/pipeline.py paranccsal ellenőrzi és fordítja a forrást, hitelesíti az SLB4 szerkezetét, majd külön VM-folyamatokban, ablak nélkül teszteli a logikát. A jelentés JSON. A --output kapcsoló új SUNAPP1 fájlt kér, amelybe a tesztelt bájtkód kerül. A két sablon saját tests.json fájlt kapott. Az API 1.4.0, az SLB4 és a SUNAPP1 változatlan.

A 47 Windows-ellenőrzés és a csomag 169 fájljának ellenőrzése sikerült. A kibővített 12 új teszt Windowson, emulált Linuxon és ASan/UBSan alatt is átment. Mindkét sablon a korábbi M15.2 csomaggal azonos bájtokat adott. A hibás elvárás után nem keletkezett alkalmazáscsomag. Alapverzió bf0aba2.

# M15.2 · Helyben ellenőrizve

Az [M15.2](docs/roadmap/M15.2.md) két külön másolható sablont ad. A Fénylánc logikai játék és a Napi lista alkalmazás egy-egy forrásból és csomagleíróból áll. A game és desktop útmutatókkal 12 téma érhető el. Az API 1.4.0, az SLB4 és a SUNAPP1 változatlan.

A 46 Windows-ellenőrzés közül a példaleltár és a csomagolás javítás utáni újrafuttatással sikerült. A 164 fájl ellenőrzőösszege egyezik. Mindkét sablon futott grafikus ablakban és telepített csomagként. Emulált Linuxon a célzott tesztek, a két új bájtkód-összehasonlítás, a windows-check és az ASan/UBSan vizsgálatok átmentek. Alapverzió dcb094e.

# M15.1 · Helyben ellenőrizve

Az [M15.1](docs/roadmap/M15.1.md) tíz magyar útmutatót tartalmaz. A `--ai-guide list` kiírja a témákat, a `--ai-guide json` géppel olvasható tárgymutatót ad. A két program ugyanazokat az aláírásokat jeleníti meg az M15.0 katalógusából. A Windows teljes útmutatója továbbra is elérhető. Az API 1.4.0, az SLB4 és a SUNAPP1 változatlan.

A 45 Windows-ellenőrzés és a 157 csomagfájl ellenőrzése sikerült. A kicsomagolt példányból mind a tíz témát, az első programot, a magyar szövegkezelést és az Exchange csomagolását ellenőriztük. Emulált Linuxon célzott tesztek, windows-check és ASan/UBSan vizsgálatok futottak. Alapverzió 1232a58.

# M15.0 · Helyben ellenőrizve

Az [M15.0](docs/roadmap/M15.0.md) közös leírásból állítja elő a fordítók és a VM szabványos interfészeit. A két program --api-json kapcsolója 14 modul 99 műveletét írja le. Az API 1.4.0, az SLB4 és a SUNAPP1 változatlan. Az állapotfájl cseréjekor az olvasó egyszer megismétli az ellenőrzést.

A 44 Windows-ellenőrzés és a 144 csomagfájl ellenőrzése sikerült. Emulált Linuxon a teljes futásban 636 teszt sikerült, 10 kimaradt, egy régi teszt a korábbi fájlban kereste a deklarációkat. A javított teszt külön átment. Az önfordítás, a windows-check és a célzott ASan és UBSan vizsgálatok sikerültek. Alapverzió 8250103.

# M14.5 · Helyben ellenőrizve

Az [M14.5](docs/roadmap/M14.5.md) a TXT, PNG, SLAS, WAV, AIFF, JSON és CSV adatok ellenőrzését, átalakítását és a leállított alkalmazások mentési helyein keresztüli adatcserét támogatja. Az Exchange példa mindkét irányt bemutatja. Az API 1.4.0, az SLB4 és a SUNAPP1 változatlan.

A 43 Windows-ellenőrzés, a csomag 142 fájljának ellenőrzése és a 16 új teszt sikerült. Emulált Linuxon 632 teszt sikerült, 10 kimaradt. Az ASan és UBSan ellenőrzés, az önfordítás és a Windows-kompatibilitási ellenőrzés átment. Az alapverzió ad9a142.

# M14.4 · Helyben ellenőrizve

Az [M14.4](docs/roadmap/M14.4.md) parancssori telepítést, felügyelt futtatást, felfüggesztést, folytatást, leállítást, frissítést és eltávolítást ad a SUNAPP1 csomagokhoz. A futtató a hat korlátot és a kifejezetten megadott jogosultságokat érvényesíti. A felfüggesztés alatt az időkeret tovább fogy. Az API 1.4.0, az SLB4 és a SUNAPP1 változatlan.

A 42 Windows-ellenőrzés, a csomag 138 fájljának ellenőrzése és a kilenc életciklusteszt sikerült. Emulált Linuxon 616 teszt sikerült, 10 kimaradt. Az állapotlekérdezés és indítás zárolási hibájának javítása után az ASan és UBSan ellenőrzés is sikerült. Az önfordítás és a Windows-kompatibilitási ellenőrzés átment. Az alapverzió 911b10a.

# M14.3 · Helyben ellenőrizve

Az [M14.3](docs/roadmap/M14.3.md) SUNAPP1 csomagolója a forrást vagy SLB4 bájtkódot, a jegyzéket, az erőforrásokat és a licencadatokat egy fájlba rendezi. Az app-info végrehajtás nélkül ellenőrzi a Main belépési pontot. A jogosultságok és korlátok érvényesítése indításkor az M14.4 feladata. A gazda-API 1.4.0 és az SLB4 változatlan.

A 41 Windows-ellenőrzés, a csomag 136 fájljának ellenőrzése és a 11 új teszt sikerült. Emulált Linuxon 607 teszt sikerült, 10 kimaradt. Az önfordítás és a Windows-kompatibilitási ellenőrzés sikerült. A csomag-, API- és képkockatesztek ASan és UBSan alatt is átmentek. Az alapverzió 9026383.

# M14.2 · Helyben ellenőrizve

Az [M14.2](docs/roadmap/M14.2.md) rácsos elrendezést, fókuszváltást, kontrolleres navigációt, két témát és magyar ékezet-összevonást ad a vezérlőkhöz. A gazda-API 1.4.0 és az SLB4 változatlan.

A 40 Windows-ellenőrzés, a csomag 133 fájljának ellenőrzése és a kilenc vezérlőteszt sikerült. A kontrollerpróba szimulált mintákat használt. Emulált Linuxon 596 teszt sikerült, 10 kimaradt. Az önfordítás és a Windows-kompatibilitási ellenőrzés sikerült. A vezérlők, az API és a képkocka tesztjei ASan és UBSan alatt is átmentek. Az alapverzió f76751f.

# M14.1 · Helyben ellenőrizve

Az [M14.1](docs/roadmap/M14.1.md) négy vezérlőt ad a Sunless példatárához. A WidgetDemo 32 kódpontos mezőt, gombot, görgethető listát és megerősítő ablakot használ. A gazda-API 1.4.0 új művelete a std.console.draw.Glyph. Az SLB4 változatlan.

A 40 Windows-ellenőrzés és a csomag 131 fájljának ellenőrzése sikerült. Emulált Linuxon 591 teszt sikerült, 10 kimaradt. Az önfordítás és a Windows-kompatibilitási ellenőrzés sikerült. A vezérlők, az API és a képkocka tesztjei ASan és UBSan alatt is átmentek. Az alapverzió f3235ab.

# M14.0 · Helyben ellenőrizve

Az [M14.0](docs/roadmap/M14.0.md) a std.console.input modullal bővíti a gazda-API-t (1.3.0). A Windows-ablak billentyűzetet, egeret, négy XInput-eszközt és Unicode szöveget kezel. Az SLB4 változatlan. Az [InputDemo](docs/roadmap/InputDemo.sun) közös akcióhoz rendeli a szóközt, a bal egérgombot és az A gombot.

Mind a 39 Windows-ellenőrzés és a csomag 125 fájljának ellenőrzése sikerült. Emulált Linuxon 587 teszt sikerült, 10 kimaradt. Az önfordítás, a Windows-kompatibilitási ellenőrzés, az API és a képkocka tesztjei is sikerültek. Az utóbbi kettőt ASan és UBSan alatt is ellenőriztük. A kontroller tesztje szimulált bemenetet használt. Az alapverzió 21d60fd.

# M13.7 · Helyben ellenőrizve

Az [M13.7](docs/roadmap/M13.7.md) opcionális voxelmodulja nyolc 4×4×4-es chunkot kezel. Egy önálló tömör chunk 96 egységlapját 6 téglalappá vonja össze. A mentés verziózott, a betöltéskor ellenőrzött világ csak siker esetén cseréli le az előzőt. Az API 1.2.0 és az SLB4 változatlan.

A 39 Windows-ellenőrzés és a csomag 123 fájljának ellenőrzése sikerült. Emulált Linuxon 587 teszt sikerült, 10 kimaradt. Az önfordítás, a Windows-kompatibilitási ellenőrzés, valamint a voxel- és 3D fizikai tesztek ASan és UBSan alatt is elvégzett ellenőrzése sikerült. Az alapverzió 2c265c3.

# M13.6 · Helyben ellenőrizve

Az [M13.6](docs/roadmap/M13.6.md) négyirányú, egységköltségű A* keresést és útvonalkövetést biztosít legfeljebb 1024 cellás TileGrid térképeken. A 32 térképen végzett összehasonlításban az úthossz és az elérhetőség egyezett a szélességi keresés eredményével. Az API 1.2.0 és az SLB4 változatlan.

Mind a 38 Windows-ellenőrzés sikerült. A csomag 118 fájljának egyezett az ellenőrzőösszege. Emulált Linuxon 581 teszt sikerült, 10 kimaradt. Az önfordítás és a Windows-kompatibilitás ellenőrzése sikerült. A navigációs és 2D ütközési tesztek ASan és UBSan alatt is átmentek. Az alapverzió a1dc742.

# M13.5 · Helyben ellenőrizve

Az [M13.5](docs/roadmap/M13.5.md) tárolónként négy kibocsátást és legfeljebb 128 részecskét kezel. A varázskör a 60. lépésnél egyszeri kisülést jelez, a 180. lépésnél befejeződik. Az API 1.2.0 és az SLB4 változatlan.

Mind a 37 Windows-ellenőrzés sikerült. A csomag 114 fájljának egyezett az ellenőrzőösszege. Emulált Linuxon 576 teszt sikerült, 10 kimaradt. Az önfordítás és a Windows-kompatibilitás ellenőrzése sikerült. Az effekt- és animációs tesztek ASan és UBSan alatt is átmentek. Az alapverzió d00aa0b.

# M13.4 · Helyben ellenőrizve

Az [M13.4](docs/roadmap/M13.4.md) sprite-lapokat és 2–64 kulcskockás helyi transzformációkat kezel. Az egyszeri, ismétlődő és oda-vissza lejátszás a rögzített szimulációs lépéseket használja. Az API 1.2.0 és az SLB4 változatlan.

Mind a 36 Windows-ellenőrzés sikerült. A csomag 108 fájljának egyezett az ellenőrzőösszege. Emulált Linuxon 570 teszt sikerült, 9 kimaradt. Az önfordítás és a Windows-kompatibilitás ellenőrzése sikerült. Az animációs és jelenettesztek ASan és UBSan alatt is átmentek. Az alapverzió 10bf0ba.

# M13.3 · Helyben ellenőrizve

Az [M13.3](docs/roadmap/M13.3.md) háromdimenziós dobozok ütközését és véges sugarak találatait vizsgálja. A karakter fal mellett csúszhat, ugorhat és talajt érhet. A lépcsőzetes terep legfeljebb 256 oszlopból áll. Az API 1.2.0 és az SLB4 változatlan.

Mind a 35 Windows-ellenőrzés sikerült. A csomag 102 fájljának egyezett az ellenőrzőösszege. Emulált Linuxon 564 teszt sikerült, 8 kimaradt. Az önfordítás és a Windows-kompatibilitás ellenőrzése sikerült. A 2D és 3D tesztek ASan és UBSan alatt is átmentek. Az alapverzió 2459677.

# M13.2 · Helyben ellenőrizve

Az [M13.2](docs/roadmap/M13.2.md) tengelyekkel párhuzamos 2D téglalapok mozgását, triggerek eseményeit és véges sugarak találatait vizsgálja. A jelenetben legfeljebb nyolc ütköző, a térképen legfeljebb 1024 csempe kérdezhető le egyszerre. Az API 1.2.0 és az SLB4 változatlan.

Mind a 34 Windows-ellenőrzés sikerült. A csomag 97 fájljának egyezett az ellenőrzőösszege. Emulált Linuxon 559 teszt sikerült, 8 kimaradt. Az önfordítás és a Windows-kompatibilitás ellenőrzése sikerült. Az öt új teszt ASan és UBSan alatt is átment. Az alapverzió 489f1a7.

# M13.1 · Helyben ellenőrizve

Az [M13.1](docs/roadmap/M13.1.md) jelenetenként nyolc entitást, hierarchikus 2D transzformációkat és opcionális sebességkomponenst kezel. A jelenetváltás képkockahatáron érvényesül. Az azonosítók az adott játékpéldányhoz tartoznak. Az API 1.2.0 és az SLB4 változatlan.

Mind a 33 Windows-ellenőrzés sikerült. A csomag 92 fájljának egyezett az ellenőrzőösszege. Emulált Linuxon 554 teszt sikerült, 8 kimaradt. Az önfordítás és a Windows-kompatibilitás ellenőrzése sikerült. A négy új teszt ASan és UBSan alatt is átment. Az alapverzió 9b3ce7c.

# M13.0 · Helyben ellenőrizve

Az [M13.0](docs/roadmap/M13.0.md) külön kezeli a szimuláció és a kirajzolás ütemét. A GameLoop 30, 60 vagy 120 Hz-et támogat, képkockánként legfeljebb nyolc frissítéssel. A FixedGame a meglévő ütemezőt és visszajátszást használja. Az API 1.2.0 és az SLB4 változatlan.

A 32 Windows-ellenőrzés és a kicsomagolt példák sikeresek. Az emulált Linuxon 550 teszt sikerült, 8 kimaradt. Az önfordítás és a Windows-kompatibilitás ellenőrzése sikerült. A négy új teszt ASan és UBSan alatt is átment. Az alapverzió 0fb177d.

# M12.5 · Helyben ellenőrizve

Az [M12.5](docs/roadmap/M12.5.md) hat grafikai profilt mér és ellenőriz. A [két sorozat](docs/benchmarks/m12.5-windows.json) összesen 25 920 mért képkockát tartalmaz. A Windows és az emulált Linux képei pontosan egyeztek az M12.4 referenciaképeivel.

Mind a 31 Windows-ellenőrzés sikerült. Emulált Linuxon 546 teszt sikerült, 8 kimaradt. Az önfordítás és a Windows-kompatibilitás ellenőrzése is sikerült. Az alapverzió 54152c3.

# M12.4 · Helyben ellenőrizve

Az [M12.4](docs/roadmap/M12.4.md) hordozható raszterizálási gyorsításokat és opcionális SSE2 képkeverést ad. A [mérésben](docs/benchmarks/m12.4-windows.json) a medián képkockaidő az M12.3-hoz képest 2D-ben 57,7%-kal, egyszerű 3D-ben 11,5%-kal, fényekkel és árnyékokkal 8,2%-kal csökkent az i5-14600KF gépen. Az ellenőrzőösszegek egyeztek.

Mind a 30 Windows-ellenőrzés sikerült. Emulált Linuxon 542 teszt sikerült, 8 kimaradt. Az önfordítás és a két rajzolási útvonal célzott ASan- és UBSan-tesztjei is sikerültek. Alapverzió 57dbae3.

# M12.3 · Helyben ellenőrizve

Az [1.2.0-s API](docs/roadmap/M12.3.md) indexelt modelleket és kötegelt rajzolást támogat. A kamera látómezején kívüli modellek árnyékai megmaradnak. A [Batch.sun](docs/roadmap/Batch.sun) négy példányt küld be egy hívással.

Mind a 30 Windows-ellenőrzés sikerült. Emulált Linuxon a megszakított tesztek újrafuttatásával 542 teszt sikerült, 8 kimaradt. Az önfordítás és a hét célzott memóriateszt is sikerült. Alapverzió 4b351be.

# M12.2 · Helyben ellenőrizve

Az [1.1.0-s gazda-API](docs/roadmap/M12.2.md) a 69 régi művelet mellett hét új hívást ad az erőforrások kezeléséhez. A [Resources.sun](docs/roadmap/Resources.sun) egy 16 bájtos textúrát és egy 64 bájtos modellt használ 180 képkockán át. A képernyőre rajzolás a grafikus Windows-változatban működik.

Az alapverzió 22bddea. Mind a 30 Windows-ellenőrzés és a teljes emulált Linux-tesztsor sikerült (540 sikeres, 8 kihagyva). Az önfordítás eredménye változatlan. Az öt célzott ASan- és UBSan-teszt, a 16 MiB-os keret határvizsgálata, valamint a kicsomagolt Windows-változat próbája is sikerült.

# M12.1 · Helyben ellenőrizve

Az [M12.1](docs/roadmap/M12.1.md) négy indítási beállítást ad a 3D mintavételhez, a pontfényekhez, az árnyékokhoz és az ablak nagyításához. Az alapbeállítás képsorai megegyeznek az M12.0 mérésével. A terhelt jelenet mediánja 6,733 ms volt (+4,32% az M12.0-hoz képest), 50%-os felbontáson teljes fényekkel 3,589 ms. [Mérési jelentés](docs/benchmarks/m12.1-windows.json).

Mind a 29 Windows-ellenőrzés sikerült. Emulált Linuxon 534 teszt átment, 7 Windows-specifikus eset kimaradt. Az önfordítás és a célzott ASan- és UBSan-ellenőrzések is sikerültek. Az alapverzió 6c1120f.

# M12.0 · Teljesítménymérés

A [mérési leírás](docs/roadmap/M12.0.md) és a [Windows-alapértékek](docs/benchmarks/m12.0-windows.json) a 16c055f motorverzióhoz tartoznak. Két teljes mérésben a képsorok egyeztek, a képkockaidő mediánja legfeljebb 0,26%-kal változott. A mérőgép i5-14600KF processzort használt. A J4005 teljesítménye és a teljes játékok FPS-e továbbra is külön mérendő.

A 28 Windows-ellenőrzés és a teljes emulált Linux-tesztsor sikerült (533 sikeres, 7 Windows-specifikus eset kihagyva). Az önfordítás és a három jelenet célzott ASan- és UBSan-vizsgálata is sikerült.

# M11.4 · Helyben ellenőrizve

Az [1.0.0-s gazda-API](docs/roadmap/M11.4.md) 69 műveletet rögzít. A két fordítás azonos bájtkódot adott. A Windows-regresszió 27 lépése, a Linux-tesztsor (529 sikeres, 7 Windows-specifikus eset kihagyva), az önfordítás és a célzott memóriavizsgálatok sikerültek. Az M11.3 és M11.4 futtatója egymás számlálóprogramját is futtatta. A módosítások a 152c1f2 alapra épülnek.

# M11.3 · Helyben ellenőrizve

Elkészült az [alkalmazásonként elkülönített mentés](docs/roadmap/M11.3.md). A [Visits.sun](docs/roadmap/Visits.sun) példa indítások között őrzi a számlálót. Négy mentési hely közösen használ 8 MiB logikai keretet. A Windows- és Linux-regresszió, az önfordítás és a megszakított mentések helyreállítási próbái sikerültek. A FAT32 és exFAT tesztek virtuális lemezeken futottak. A módosítások a c107d23 alapra épülnek.

# M11.2 · Helyben lezárva

A [záró ellenőrzés](docs/roadmap/M11.2.md) sikerült. Linuxon a teljes tesztsor és két tiszta önfordítás egyező eredményt adott. Windows alatt NTFS-en, FAT32-n és exFAT-on is ellenőriztük a mentést. Az utóbbi két fájlrendszert virtuális lemezen vizsgáltuk. A c107d23 commit felkerült a main ágra.

# M11.1 · Windows x64 – helyben ellenőrizve

Az [ablak- és eseménykezelés](docs/roadmap/M11-architecture.md) és a többi közös felület Windows-változata elkészült. A kattintáskezelés javítása után lezárult a [helyi ellenőrzés](docs/roadmap/M11.1-validation.md). A 37 modul és 61 futás referenciája változatlan. Az M11.0 Apps kiadás és az SLB4 formátum megmaradt.

# Sunless · M11.0 · Sunless Apps · 2026-12-26

A `mingw32-make windows` elkészíti a `sunless.exe`, a `sunless-vm.exe` és a `sunlessapps.exe` fájlt. A Windows x64 csomagban a grafikus indító mellett ott van a `sunapps/Arena.sun` és a `sunapps/StarCatcher.sun`. Mindkettő önálló, nem igényel Pythont vagy külső játékadatot.

~~~powershell
.\sunlessapps.exe
.\sunless.exe check sunapps\Arena.sun
.\sunless.exe --steps 0 --allow console.write --allow-read sunapps run sunapps\Arena.sun
py -3 tests/m11_0_sunlessapps.py
~~~

A GDI-menü az indító melletti mappát olvassa. ↑/↓ vagy kattintás választ, Enter, dupla kattintás vagy 1–9 indít. C csak ellenőriz, R újraolvas, Esc bezárja az indítót. A fejlécből a cím és a leírás jelenik meg. A futtató kizárólag konzol- és grafikus hozzáférést, valamint a `sunapps` könyvtárra olvasási jogot ad. A korlátlan lépéskeret miatt csak megbízható kódot indíts.

A `std.fs.ListDir` a megnyitott olvasási gyökéren belüli fájlneveket adja vissza rendezett `List<Text>` értékként. A `std.fs.NameAt` index alapján kér le egy nevet. Az SLB4 46-os utasításának aláírásait a [bájtkódleírás](spec/bytecode/format.md) rögzíti. A régi programokhoz a forráscsomagolók változatlan interfészt adnak. A megjegyzések és a szövegliterálok nem aktiválják az új deklarációkat.

**Windows x64 ellenőrzés** · [GitHub Actions](https://github.com/Ny00oo/sunlesslang/actions/runs/51485765312), Windows Server 2022, MinGW-w64. A fordítás hiba és figyelmeztetés nélkül lefutott. A három új teszt ellenőrizte a két forrást, az indító ablakát, a hibás forrást, a frissítést, a billentyűs és egérrel indított játékablakokat, az UTF-8 fájlneveket, az üres listát és a tiltott útvonalakat, köztük a Windows junctiont. A teljes Windows-tesztsor, a 37 modul 61 futtatása és az önfordítási fixpont sikeres. A fordító SHA-256 lenyomata továbbra is `5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7`.

## Sunless · M10.5 · Dinamikus pontfényárnyékok · 2026-12-23

## M10.5 · Pontfények vetett árnyékai

Az AZARISZ 3D-ben az oltár, a kincsesláda, a játékos és a mozgó varázslatok külön árnyékot vetnek a környező tárgyakról. A fényforrás és az árnyékvető elmozdulása is módosítja az árnyékot. Ha egy akadály eltakarja az egyik fényt, a többi továbbra is megvilágíthatja ugyanazt a felületet.

A `std.console.draw` meglévő hívásaival a rajzolási sorrend dönti el, melyik pontfény vet árnyékot.

1. `Begin3D` után add meg az árnyékot vető fényeket a `PointLight3D [x y z radius rgb percent]` hívással. Összesen legfeljebb nyolc pontfény használható. A sugár pozitív, az RGB 24 bites, az erősség 0–400%.
2. `BeginShadow3D [centerX centerZ span dx dz]` után egyszer rajzold meg az árnyékvetőket. A nap 768×768-as térképe és a pontfényenkénti hat 128×128-as mélységtérkép ugyanazt a geometriát használja. A pontfények hatótávolságát a sugár adja meg, a nap térképének mérete nem korlátozza őket.
3. `EndShadow3D []` után adhatsz hozzá árnyék nélküli pontfényeket. Rajzold meg a látható terepet, tárgyakat és szereplőket. A fényt körülvevő világító burkot csak ebben a lépésben rajzold ki, különben eltakarhatja a saját fényét.
4. A következő képkockán ismételd meg a lépéseket az aktuális pozíciókkal. A 128 alatti effektív alfa nem vet árnyékot.

A hat térképlap a fényforrás körüli teljes teret lefedi. Az éleken átfedő mintavétel és négy mélység-összehasonlítás lágyítja az árnyék határát. A nyolc fény mélységtérképeinek teljes tárigénye 3 MiB. A meglévő SLB4 interfész változatlan.

~~~powershell
mingw32-make windows
.\sunless.exe check examples\engine3d\Azarisz3D.sun
py -3 tests/m10_0_terrain3d.py
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
~~~

A [Windows x64 tesztág](https://github.com/Ny00oo/sunlesslang/actions/runs/51354228267) mindkét futtatót fordítói figyelmeztetés nélkül építette. A natív képpontpróba ellenőrizte a hat irányt, a lapok találkozását, a fény mozgatását, két szín független árnyékolását, az alfa szerinti kivágást, a képkockák közti törlést és az árnyék nélküli fényt. Az AZARISZ mindhárom kasztja, az önfordítási fixpont és a 37 modul 61 futása sikeres volt.

## Sunless · M10.4 · Dinamikus fények és vetett árnyékok · 2026-12-23

## M10.4 · Dinamikus fények és vetett árnyékok

Az AZARISZ 3D-ben az oltár türkiz fénye együtt mozog a lebegő kristállyal, a láda borostyánszínben világít. A fények a tárgy használatakor kialszanak. A harcos fénye a kaszttal, a támadással és a védekezéssel változik. Az ellenséges varázslatok mozgás közben megvilágítják a környezetüket.

A nap a romok, a szereplők és a fegyverek aktuális geometriájából vet árnyékot a dűnékre. Az M10.4-ben a pontfények még nem vetettek külön árnyékot. A háttér és a HUD külön rajzolódik. Az indítóparancs változatlan.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
~~~

A `std.console.draw` hívásait ebben a sorrendben használd.

1. `Begin3D` beállítja a kamerát, törli a korábbi fényeket és kikapcsolja az előző árnyéktérképet.
2. `BeginShadow3D [centerX centerZ span dx dz]` után rajzold meg az árnyékvetőket. A 768×768-as térkép a világ XZ síkján egy `span` oldalhosszú négyzetet fed le. A napsugarak iránya `(dx, -1000, dz)`. A 128 alatti effektív alfa nem vet árnyékot.
3. `EndShadow3D []` után a fényképezőgép nézetében folytatódik a rajzolás. A térképen kívüli felületekre nem vetül árnyék.
4. `PointLight3D [x y z radius rgb percent]` világtérben legfeljebb nyolc fényforrást enged. A sugár pozitív, az RGB 24 bites, az erősség 0–400%. A fény a következő felületekre hat.
5. Rajzold ki a látható terepet, tárgyakat és szereplőket a szokásos színes vagy UV-textúrázott lapokkal.

A [Windows x64 ellenőrzés](https://github.com/Ny00oo/sunlesslang/actions/runs/51349459828) során mindkét bináris figyelmeztetés nélkül fordult. A `py -3 tests/m10_0_terrain3d.py` a natív képpontpróbával együtt ellenőrizte a napirány megfordítását, a vetett árnyék helyét, a színes fények összeadását, a hatósugarat, a fénykorlátot és az új képkocka alapállapotát. Az AZARISZ három kasztja, az Options menü, az önfordítási fixpont és a 37 modul 61 futása is átment. A csomagban az `Azarisz3D.png` mutatja a megvilágított jelenetet.

## Sunless · M10.3 · UV-textúrázás · 2026-12-23

## M10.3 · UV-textúrázás az AZARISZ 3D-ben

A homokdűnéken a szél formálta barázdák a terepcellák határain át folytatódnak. Az oszlopok és a boltívek kőtömbjeinek mintáját a játék a homokkal együtt induláskor állítja elő. Mindkét 32×32-es RGBA8 textúra a zene nélküli módban is elérhető.

A `std.console.draw.TriUV` és a `QuadUV` a `Begin3D` mélységpufferét használja. Csúcsonként az X, Y, Z világkoordinátákat és az U, V textúrakoordinátákat add meg. A bal felső sarok (0, 0), az ismétlési periódus 1000 mindkét tengelyen. Az utolsó három bemenet a színárnyalat (fehér = 16777215), a szélesség és a magasság. A `read` paraméter pontosan szélesség × magasság × 4 bájt, legfeljebb 8 MiB. A nulla alfa a színt és a mélységet is érintetlenül hagyja. A részben átlátszó felületeket hátulról előre rajzold. A pontos aláírásokat a `--ai-guide` tartalmazza.

A közeli síknál a raszterizáló a geometriával együtt vágja az UV-koordinátákat. Vetítés után az U/Z, V/Z és 1/Z interpolációjából állítja vissza a mintavétel helyét. A legközelebbi texelt a felület színével, a napfénnyel és a köddel együtt jeleníti meg. A korábbi egércélzás és Options menü továbbra is használható.

~~~powershell
mingw32-make windows
.\sunless.exe check examples\engine3d\Azarisz3D.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
~~~

A [Windows x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/51344029843) során a `py -3 tests/m10_0_terrain3d.py` a perspektívát, az RGBA-sorrendet, az átlátszó texelek mélységét, a közeli vágást, az ismétlést és a hibás pufferméret elutasítását ellenőrizte. Mindhárom kaszt ablakos próbája, az önfordítás és a 37 modul 61 futása sikerült. A Windows-csomagban az `Azarisz3D.png` mutatja a textúrázott romokat.

## Sunless · M10.3 · 3D egércélzás és angol Options menü · 2026-12-23

A `std.console.draw` új műveletei a `SetMouseCapture [enabled:Bool] -> Bool`, `MouseDeltaX [] -> I32` és `MouseDeltaY [] -> I32`. A két fordító a meglévő SLB4 konzolműveleteket használja. A VM ellenőrzi a pontos típusokat és a `console.write` jogosultságot.

Az **AZARISZ 3D** és a **Sanctum Terrain** aktív 3D nézetében az egér mozgatásával körbefordulhatsz és döntheted a kamerát. Fókuszvesztéskor a kurzor felszabadul. Az AZARISZ címképernyőjén, szünetben és menüben, valamint a 2D játékokban szabadon használhatod az egeret.

Az AZARISZ-ban az **Esc** megnyitja az Options menüt és megállítja a játékot. Újabb **Esc** visszavisz. Navigálj a nyilakkal és az Enterrel, vagy kattints a sorokra.

- **Mouse Aiming** alapból ON. Kikapcsolva is használhatod a nyilakat, a bal gombos támadást és a jobb gombos védekezést.
- **Key Bindings** alatt válassz műveletet, majd a *Press a key...* feliratnál nyomj betűt, számot, Space-t, Shiftet vagy Ctrl-t. Az M, P, Q és R foglalt. Ütközéskor a két művelet billentyűt cserél. A 11 beállítás kasztváltáskor megmarad, kilépéskor törlődik.
- **Music Volume / SFX Volume** 0–100% között, 10 százalékpontos lépésekben állítható. A két nyílra kattintva is módosíthatod a hangerőt. Az SFX beállításakor próbahang szól. Az M némítása elsőbbséget élvez.
- **Quit Game?** alatt a **Yes** kilép, a **No** visszavisz az Options menübe.

~~~powershell
mingw32-make windows
.\sunless.exe check examples\engine3d\Azarisz3D.sun
py -3 tests/m10_3_mouse_aim_options.py
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
~~~

A [Windows x64 tesztág](https://github.com/Ny00oo/sunlesslang/actions/runs/51338153937) mindkét binárist figyelmeztetés nélkül fordította. Sikeres volt a natív egérmozgás és a fókuszváltás próbája, a menüállapotok ellenőrzése és az ablakos hangerőállítás kattintással (40% → 50%). A csomag tartalmazza az `Options.png` képernyőképet. A 37 modul 61 futása sikerült, a bootstrap fixpont változatlan.

## Sunless · M10.2 · Korlátlan játékmód · 2026-12-23

A `--steps 0` a `run` és az `exec` parancsnál kikapcsolja az utasításlimitet. Csak megbízható játékhoz ajánlott. Kapcsoló nélkül a keret továbbra is 1 000 000 utasítás. Pozitív keretnél az N+1. utasítás előtt a VM `SL-R003` hibával leáll. A CLI előjel nélküli decimális értékeket fogad el 18446744073709551615-ig. A profilozás, a jogosultságok, a memóriakorlátok és a külön fordítói keret változatlanul működnek.

~~~powershell
mingw32-make windows
py -3 tests/m10_2_unlimited_steps.py
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
~~~

A [Windows x64 ellenőrzés](https://github.com/Ny00oo/sunlesslang/actions/runs/51330257626) mindkét binárist figyelmeztetés nélkül fordította. A célzott teszt a VM-profilból ellenőrzi a pontos leállási határt, az alapkeretet, a korlátlan futást és az 50 milliárdos keretet. A 37 modul 61 futása és az önfordítási fixpont ellenőrzése sikeres volt. Az M6 két korábbi CLI-tesztjében a régi felső határ helyett a 64 bites túlcsordulás az elutasítandó eset.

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

### Megvalósítás és ellenőrzés

A játék a Sanctum Terrain 3D műveleteit használja. Az egyes rétegek új mélységpuffert és a kamera elmozdulásával arányos eltolást kapnak. A torony felső sávjai fokozatosan áttetszővé válnak. A sivatagban a talajmagasságot a kirajzolt háromszög síkja adja. Az M10.0 raszterizáló és az SLB4 formátum változatlan.

A [Windows Server 2022 x64 tesztsor](https://github.com/Ny00oo/sunlesslang/actions/runs/51324312434) sikerült. A `mingw32-make windows` fordítása 0 hibát és 0 figyelmeztetést adott. A `py -3 tests/m10_1_azarisz3d.py` ellenőrizte a forrást és a bájtkódot, a négy réteg eltolását, a torony elhalványulását, az ugrást, a harci állapotokat és a képességek időzítését. Mindhárom kaszt ablakos próbája sikerült. A Crosser célrögzítéssel mindhárom fázison át legyőzte a Kriptakirályt. A csomag az ablakból rögzített `Azarisz3D.png` képet is tartalmazza.

A korábbi demók, a diagnosztika, az AI-útmutató, a 37 referenciamodul 61 futása, az önfordítási fixpont és a kiadási csomag ellenőrzése is sikerült.

## Sunless · M10.0 · 3D terepmotor · 2026-12-23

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

### Motor és ellenőrzés

A `runtime/raster3d.c` C17-ben végzi a perspektivikus vetítést, a közeli sík szerinti vágást, a hátsó lapok eldobását, a képpontonkénti mélységtesztet, az irányított megvilágítást és a ködöt. A Win32 ablakban a natív 3D és a 2D HUD közös, felülről lefelé tárolt képpontpuffert használ. A grafikus ablakhoz továbbra is Windows szükséges. A fordítók a meglévő SLB4 konzolműveletet használják. A részleteket a [motorreferencia](docs/engine_2d.md) tartalmazza.

A [Windows Server 2022 x64 ellenőrzés](https://github.com/Ny00oo/sunlesslang/actions/runs/51208184121) sikerült. A `mingw32-make windows` fordítása 0 hibát és 0 figyelmeztetést adott. A `py -3 tests/m10_0_terrain3d.py` ellenőrizte a vetítést, a vágást, a két rajzolási sorrendet, a mélység törlését, a 2D fedőréteget, a forrást és a bájtkódot. A terep-interpoláció, a hídfelület, az ugrás, a két kameramód és az ablakos képrögzítés is átment. A Windows-csomag tartalmazza a `SanctumTerrain.png` képernyőképet.

A korábbi demók, a diagnosztikai és útmutatótesztek, a 37 referenciamodul 61 futása, az önfordítási fixpont és a csomagellenőrzés sikerült. A Linux-fordítást ez a tesztfutás nem vizsgálta.

## Sunless · M9.5 · AZARISZ · 2026-12-23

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

### Ellenőrzés

A [Windows x64 tesztsor](https://github.com/Ny00oo/sunlesslang/actions/runs/51201039419) sikerült. A `mingw32-make windows` fordítás 0 hibát és 0 figyelmeztetést adott. A `py -3 tests/m9_5_azarisz.py` ellenőrzi a forrást, a bájtkódot, a kasztok statjait, a vérzést, a hárítást és blokkolást, a visszaverést, a kitérést, a szintlépést és a sorozatok lövésszámát. Mindhárom kaszt ablakos próbája sikerült. A Crosser végigjátszotta a főterem tesztjét a zárt kaputól a háromfázisú főellenfél legyőzéséig.

A korábbi demók, a 37 referenciamodul 61 futása, az önfordítási fixpont és a Windows-csomag ellenőrzése is sikerült. Az SLB4 formátuma változatlan. Az új billentyűk a Shift, a Tab és az F.

## Sunless · M9.4 · Natív kör- és vonalrajzolás · 2026-12-23

A `std.console.draw` modulban a `Circle` kitöltött körlemezt, a `Line` egy képpont széles, mindkét végpontját tartalmazó szakaszt rajzol. Mindkét művelet követi a kamerát, és csak a látható képrészletet járja be. A [motorreferencia](docs/engine_2d.md) tartalmazza az aláírásokat és a határeseteket.

A `sunless.exe --ai-guide` és a `sunless-vm.exe --ai-guide` ugyanazt a [puskát](SUNLESS_AI_PROMPT.md) adja. A 77 soros Star Well sablon a csillagot és a csóváját már a két új művelettel rajzolja.

A [Windows x64 ellenőrzés](https://github.com/Ny00oo/sunlesslang/actions/runs/51194805279) sikerült. A `mingw32-make windows` fordítás 0 hibát és 0 figyelmeztetést adott. A képponttesztek ellenőrizték a kör határát, a szakasz két irányát, a vágást, a kameraeltolást és az I32 szélsőértékeit. A 14 diagnosztikai és útmutatótesztben a sablon ellenőrzése és futtatása is sikerült. A demók, a 37 modul 61 futása és az önfordítási fixpont tesztje is átment.

## Sunless · M9.3b · Másolható játékfejlesztői útmutató

A [SUNLESS_AI_PROMPT.md](SUNLESS_AI_PROMPT.md) egyetlen másolható blokkban tartalmazza a nyelvi mintákat, a négy 2D modul 22 műveletének aláírását, a bemenet, a kamera, az SLAS-képek és a hang használatát, valamint a 88 soros Star Well játékot. A beillesztés után a végére írd a játékötletedet. A `Game.sun` sablon külső fájl nélkül fut.

~~~powershell
.\sunless.exe --ai-guide
.\sunless-vm.exe --ai-guide
.\sunless.exe check Game.sun
.\sunless.exe --steps 0 --allow console.write run Game.sun
~~~

A Windows-build ugyanazt a Markdown-fájlt ágyazza mindkét futtatóba, a csomag külön is tartalmazza. A [Windows x64 teszt](https://github.com/Ny00oo/sunlesslang/actions/runs/51187773139) ellenőrizte a bájtpontos kimenetet és a naplómentes kilépést. A [tesztprogram](tests/m9_3_error_log.py) a modulok aláírásait a `tools/stdlib.json` alapján ellenőrizte, a játékot ideiglenes fájlba mentette, ellenőrizte és ablakban futtatta, majd törölte a fájlt. A MinGW-fordítás figyelmeztetés nélkül elkészült. A 14 CLI-teszt, a korábbi demók, a 37 modul 61 referenciafuttatása és az önfordítási fixpont is sikerült.

## Sunless · M9.3 · Napi diagnosztikai napló

A Windows CLI és a VM nem nulla kilépéskor az indítási mappa `error/log_YYYY-MM-DD.log` fájljához fűz egy UTF-8 JSON-sort. Sikeres parancs nem hoz létre naplót. A gazda a program írási engedélyeitől függetlenül dolgozik. Az eredeti kilépési kód és hibakimenet akkor is megmarad, ha a naplóhely nem írható.

Az [útmutató](docs/human/windows.md) bemutatja az új `sunless.exe check SOURCE.sun` parancsot és a napló olvasását. A bejegyzésben szerepel a helyi idő, az argumentumlista, a kategória, a kód, a hibaüzenet, az ismert forráshely és a javítási javaslat. A VM a hibától a belépési pontig rögzíti a hívásokat. Az SL-F002 diagnózis felsorolja a hiányzó kapcsolókat. Az önálló SLB-fájlhoz a VM utasításszámot és a rendelkezésre álló pozíciókat adja, forrásútvonalat nem talál ki.

A [Windows x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/51184008700) során a MinGW-build fordítói figyelmeztetés nélkül elkészült. Mind a 11 [naplóteszt](tests/m9_3_error_log.py) átment, köztük a párhuzamos hozzáfűzés, a fájlvédelem, az importált forrás helye, az I/O-hiba, a nullával osztás és a lépéslimit. A demók, a 37 modul 61 referenciafuttatása, az önfordítási fixpont és a kiadási csomag ellenőrzése is sikerült.

## Sunless · M9.2b · Hangkeverés és Ember Vale · 2026-12-22

Az [Ember Vale](examples/engine2d/SurvivorDemo.sun) új, 64 másodperces, ötsávos [MIDI-zenét](examples/engine2d/audio/ember_vale.mid) kapott. A 32 ütemes d-moll témát a [generátor](tools/ember_vale.py) készíti. A játék futtatásához nem kell Python.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\SurvivorDemo.sun
~~~

Az Ember Vale, Orbit 09, Nightfall és Relay 11 közös [hangvezérlője](examples/engine2d/Sound.sun) az M minden lenyomására vált. A sorrend mindkettő → csak effektek → csend → csak zene → mindkettő. A HUD mutatja az állapotot. A Relay 11 térképe az N gombbal kapcsolható.

A MIDI-renderelés és a végső PCM-keverés kemény levágását lágy határolás váltotta fel. A hangerő fokozatosan változik, a megszakított hangok röviden lecsengenek. A WinMM-kimenet 3 helyett 6 darab 10 ms-os pufferrel indul.

A [Windows x64 tesztsor](https://github.com/Ny00oo/sunlesslang/actions/runs/51124045959) figyelmeztetésmentes MinGW-fordítással zárult. A MIDI és nyolc egyidejű effekt mért csúcsa 26 877, a 24 hangos akkordé 27 872 volt. Az AudioDemo, a játékok, az M és N ablaktesztjei, a 37 modul 61 referenciafuttatása, a bootstrap és a csomagellenőrzés sikerült. Ezek digitális mintákon végzett mérések. A fizikai hangkimenet minőségét és a felhasználó gépén esetleg előforduló pufferkiürülést a CI nem méri.

## Sunless · M9.2 lezárva · Ember Vale · 2026-12-22

Az [Ember Vale](examples/engine2d/SurvivorDemo.sun) túlélőjátékban a kard automatikusan a legutóbbi mozgásirányba vág. A kamera követi a játékost, a közeli XP-kristályok maguktól hozzárepülnek. A denevérek, zombik és páncélozott démonok hullámai 15 másodpercenként erősödnek.

Szintlépéskor a harc megáll. A [nyolc fejlesztés](docs/engine_2d.md) közül három különbözőt kínál fel a játék. Fejleszthető a kard, az aura, a tűzgömb, a jéggömb és a láncvillám, valamint a futás, az életerő és a páncél. A választáshoz használd az 1–3 gombokat, a nyilakat és az Entert vagy a szóközt, illetve kattints a kártyára.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\SurvivorDemo.sun
~~~

A [Windows x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/51116213463) során a MinGW-build fordítói figyelmeztetés nélkül elkészült. A Smoke ellenőrizte a képességeket, a kristálygyűjtést, a szintlépést és az újrakezdést. Az ablakteszt három indítással ellenőrizte a három választási módot és a szünetet. A korábbi demók, a 37 modul 61 referenciafuttatása, az önfordítási fixpont és a csomagellenőrzés is sikerült.

## Sunless · M9.1 lezárva · Orbit 09 · 2026-12-22

Az [Orbit 09](examples/engine2d/ShooterDemo.sun) játékban az 1 a lézert, a 2 az ötlövedékes szórófegyvert, a 3 az ionágyút választja. Lépcsőzetes támadások, páros rajok és páncélos kíséret váltják egymást. A harmadik hullám végén Warden, a hatodik végén Mantis jön, utána felváltva térnek vissza.

A [három fázisban](docs/engine_2d.md) a főellenség és a játékos hajójának rajza is változik. Kétharmad életerőnél a kamera felülnézetből oldalra vált, egyharmadnál a játékos mögé kerül. A vezérlés képernyőhöz igazodik. A nézetváltás eltávolítja a korábbi lövedékeket, és legalább 0,9 másodperc védelmet biztosít. Az M9.0 toplistái tovább használhatók.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d --allow-write examples\engine2d\save run examples\engine2d\ShooterDemo.sun
~~~

A [Windows x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/51107264983) során a MinGW-build fordítói figyelmeztetés nélkül elkészült. A Smoke a fegyvereket, a hullámokat, a vetítést és a támadási mintákat ellenőrizte. A BossRun automatikus célzással és pajzzsal mindkét főellenséget legyőzte. Az ablakteszt a Warden mindhárom fázisáról képet készített. A mentési tesztek, a korábbi demók, a 37 modul 61 referenciafuttatása és az önfordítási fixpont is sikerült.

## Sunless · M9.0 lezárva · Orbit 09 · 2026-12-22

A [ShooterDemo.sun](examples/engine2d/ShooterDemo.sun) felülnézetes űrlövölde. A három csillagréteg, a ködsáv és a gyűrűs bolygó eltérő sebességgel sodródik. A drónok és elfogók után minden harmadik hullám végén csatahajó érkezik. A Space, az Enter vagy a bal egérgomb indít és tüzel. A WASD vagy a nyilak mozgatnak. A P szünetet tart, az R vereség után újrakezd, az Esc kilép.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d --allow-write examples\engine2d\save run examples\engine2d\ShooterDemo.sun
~~~

A játék a pontszám és az elért hullám alapján vezeti az öt legjobb eredményt. A `std.fs.WriteAll` hozza létre a hiányzó fájlt. A Windows gazda külön ellenőrzött művelettel fűzi hozzá az új rangsort. Más fájlok felülírására nincs lehetőség. A [motorreferencia](docs/engine_2d.md) tartalmazza a mentési formátumot, a jogosultságokat, az erősítőket és a hullámkezelést.

A [Windows x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/51098009594) során a MinGW-build fordítói figyelmeztetés nélkül elkészült. A teszt ellenőrizte az élő ablakot, a szünetet, a főellenség sortüzét, a három erősítőt és a toplistát. A külön folyamatokban végzett visszaolvasás, a GameOver utáni mentés, a sérült fájl megőrzése és az eltérő írási könyvtár elutasítása sikerült. A korábbi demók, a gazdatesztek, a 37 modul 61 referenciafuttatása és az önfordítási fixpont is átment.

## Sunless · M8.11b lezárva · Relay 11 célzás · 2026-12-22

Mindhárom fegyver az alsó harmadból indul. A jobb egérgombot vagy a Q-t nyomva tartva a pisztoly és a plazmapuska középre emelkedik. A nézet 1,3×-osra nagyít, csökken a lengés és a fordulási sebesség, megszűnik a sorozatlövések szórása. A plazmapuska áttetsző keretet kapott. A [motorreferencia](docs/engine_2d.md) tartalmazza a `Scope` hívást és a fegyverpozíciókat.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\RaycasterDemo.sun
~~~

A [Windows x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/51004555755) ellenőrizte a három fegyver helyét, a célkeresztet, a nagyítást, a keret színkeverését és a normál látószög visszaállítását. Sikerült az automatikus végigjátszás, a korábbi demók ellenőrzése, a 37 modul 61 referenciafuttatása és az önfordítási fixpont. A csomag a normál és célzott nézetről is tartalmaz képet.

## Sunless · M8.11 lezárva · Relay 11 · 2026-12-22

A [Relay 11](examples/engine2d/RaycasterDemo.sun) az első belső nézetű Sunless-demó. Mozgásig, fordulásig vagy támadásig az őrök várnak. Az E vagy a Space nyitja a közeli ajtót. A középső teremben vedd fel a kulcsot, majd a második ajtón túl menj a zöld kijárathoz.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\RaycasterDemo.sun
~~~

A [natív sugárvető](runtime/raycast.h) a falakhoz, az őrök látóvonalához és a lövésekhez közös DDA-t használ. A képpontonkénti mélységpuffer takarja a robotokat és a tárgyakat. A két ajtó időzítését, a három fegyvert, a robotok viselkedését, az életerőt, a lőszert és a pontozást a Sunless-program kezeli. Az SLB4 formátum és a verziózott fordító változatlan. Az irányítás és a tíz új művelet a [motorreferenciában](docs/engine_2d.md) található.

A [Windows x64 teszt](https://github.com/Ny00oo/sunlesslang/actions/runs/51001235428) a zárt és részben nyitott panelt, a találatokat, a takarást, a jogosultságokat és az élő ablakot is ellenőrzi. A `Timed` mindkét őrt legyőzi, felveszi a lőszert és a kulcsot, áthalad mindkét ajtón, és 350 ponttal teljesíti a pályát. A kézi játékhoz a `Main` belépési pontot használja a fenti parancs.

A MinGW Windows-build fordítói figyelmeztetés nélkül elkészült. A Pulse, Arena, SpriteDemo, AudioDemo, WorldDemo és PlatformerDemo ellenőrzése, a hat gazdateszt, a 37 modul 61 referenciafuttatása és az önfordítási fixpont sikerült.

## Sunless · M8.10 lezárva · Nightfall, három pálya és járőrök · 2026-12-22

A [Nightfall](examples/engine2d/PlatformerDemo.sun) három pályáján összesen kilenc kristályt gyűjthetsz össze. A sárga platformok magukkal visznek. Ugord át a piros őröket, és juss el a világító kapuig. A második pályán balra kell haladnod.

A **Space** indít, ugrik és a kapunál továbbléptet. Magasabb ugráshoz tartsd lenyomva. Az A/D vagy a vízszintes nyilak mozgatnak. A P szünetet tart vagy folytat. Vereség után az R az aktuális pályát indítja újra, győzelem után az elsőt. Az Esc kilép. Az F11 és az Alt+Enter teljes képernyőre vált és vissza.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\PlatformerDemo.sun
~~~

A [Platform.sun](examples/engine2d/Platform.sun) az aktív fizikai lépésekből számítja a platformok és az ellenfelek pozícióját. A Rooftops pályán egy, a tükrözött West Wind pályán kettő, a Skyline pályán három mozgó platform van. Szünetben a járőrök és a platformok megállnak. A [motorreferencia](docs/engine_2d.md) tartalmazza a pályák kiosztását, a Cleared állapotot és a pontozási szabályokat.

A [Windows x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/50996277124) során a Smoke ellenőrizte a landolást, a platformmal együtt mozgó karaktert, az őr fordulását, az ütközéseket és a pálya újraindítását. A Timed a teljes képernyős API használatával mindhárom pályát teljesítette és kilenc kristállyal ért célba. A korábbi demók, a hat gazdaadapterteszt, a 37 modul 61 referenciafuttatása és az önfordítási fixpont is sikerült.

## Sunless · M8.9 lezárva · Nightfall és keret nélküli teljes képernyő · 2026-12-22

A [Nightfall](examples/engine2d/PlatformerDemo.sun) oldalnézetes játékban három kristályt gyűjthetsz össze a tetők között. A jobb felső kapuhoz kell eljutnod. A Space indít, utána ugyanazzal a billentyűvel ugorhatsz. Magasabb ugráshoz tartsd lenyomva. A/D vagy a vízszintes nyilak mozgatnak. A P szünetet tart vagy folytat, az R vereség és győzelem után újraindít. Az Esc kilép. Az F11 és az Alt+Enter minden grafikus demóban teljes képernyőre vált és vissza.

A kibontott Windows-csomag gyökeréből futtasd. Az olvasási engedély az Orbit MIDI-zenéhez kell.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\PlatformerDemo.sun
~~~

A [motorreferencia](docs/engine_2d.md) bemutatja a ToggleFullscreen műveletet, a 600 × 400-as logikai kép arányos skálázását és az egér visszavetítését. A gyorsbillentyűk a régi grafikus demókban is működnek. A játék újrafelhasználható moduljai a [Platform](examples/engine2d/Platform.sun) és a [Particles](examples/engine2d/Particles.sun).

A Nightfall öt jelenetet, 8 ms-os fizikai lépést, változó magasságú ugrást, gyorsítást, fékezést és tengelyenkénti csempeütközést használ. Az ugrást és a landolást por, a kristályfelvételt szikra, a tüskéket robbanás jelzi. Az Orbit MIDI-t a zenei csatorna ismétli, a játékesemények a Tone műveletet használják.

A [Windows x64 ellenőrzés](https://github.com/Ny00oo/sunlesslang/actions/runs/50992918233) tesztelte az F11 és Alt+Enter váltást, az ablak visszaállítását, az egérkoordinátákat, az ütközéseket, a szünetet és a kétféle befejezést. A Timed a teljes képernyős API-val váltott oda és vissza, mindhárom kristályt begyűjtötte és elérte a kaput. Az önálló run próba a PlatformerDemo.png fájlba mentette a játék képét. A Pulse, Arena, SpriteDemo, AudioDemo és WorldDemo, a hat gazdaadapterteszt, a 37 modul 61 referenciafuttatása és az önfordítási fixpont is sikerült.

## Sunless · M8.8 lezárva · Csempeütközés és olvasható útjelző · 2026-12-22

A [WorldDemo](examples/engine2d/WorldDemo.sun) rókája a tábla déli szomszédjából indul. A Space megnyitja a róka fölötti szövegbuborékot. Nyugatra az erdei elágazás, keletre a túlpartra vezető híd található. Újabb gombnyomásra vagy távolodásra a buborék bezárul. A nyilak és a WASD mozgatják a rókát, az Esc kilép.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\WorldDemo.sun
~~~

A [mozgásszabályok](docs/engine_2d.md) ugyanazt a world.map rácsot használják, amelyet a Tilemap kirajzol. A 24 × 24-es ütköződoboz a fák, kövek, táblák és vízcsempék szélén megáll. A két tengely külön kezelése lehetővé teszi az akadályok melletti elcsúszást. A folyón csak a 17-es hídcsempéken lehet átkelni.

A [Windows x64 teszt](https://github.com/Ny00oo/sunlesslang/actions/runs/50988799726) ellenőrizte a két partot, a híd szélét, a fát, a követ, a táblát, valamint a buborék nyitását és bezárását. A Smoke 128 lépésben átkelt a hídon. A run próba Space billentyűüzenettel nyitotta meg a buborékot, majd elmentette a kliensablak képét a Windows-csomag WorldDemo.png fájljába. Sikeres volt a négy korábbi demó, a hat gazdaadapterteszt, a 37 modul 61 referenciafuttatása és az önfordítási fixpont.

## Sunless · M8.7 lezárva · Sprite-animáció, kamera és csempetérkép · 2026-12-22

A [WorldDemo](examples/engine2d/WorldDemo.sun) 32 × 24 csempés, 1024 × 768 képpontos pályán fut. A nyilak vagy a WASD mozgatják a rókát, az Esc kilép. A karakter irányonként négy képkockát használ. A kamera a pályahatárok között követi a mozgást, a HUD a világkoordinátákat és az aktuális képkockát mutatja.

~~~powershell
mingw32-make windows
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\WorldDemo.sun
~~~

A [std.console.draw](docs/engine_2d.md) négy új művelete a Camera, HudRect, Region és Tilemap. A háttérpufferbe egyetlen AlphaBlend hívás másolja a térkép látható részét. A forrás a 128 × 64-es SLAS v1 RGBA8 kép és a 768 bájtos, sorfolytonos world.map. A régi példák forrása és az SLB4 formátum változatlan.

A [Windows x64 tesztfutás](https://github.com/Ny00oo/sunlesslang/actions/runs/50985901788) ellenőrizte a kivágott képpontokat, a csempék láthatóságát, a szélső koordinátákat és a fix HUD-ot. A WorldDemo Smoke 32 lépésen át mozgatta a karaktert. A run próba a kliensablak képét a Windows-csomag WorldDemo.png fájljába mentette. Sikeres volt a Pulse, Arena, SpriteDemo és AudioDemo próbája, a hat gazdaadapterteszt, a 37 modul 61 referenciafuttatása és az önfordítási fixpont.

## Sunless · M8.6 lezárva · General MIDI hangszerek és dobok · 2026-12-21

A [MIDI-szintetizátor](docs/engine_2d.md) 128 dallamhangszert és a 10. csatorna 47 ütőhangját támogatja. A [hangszíntáblázat](runtime/gm_bank.h) saját szintézisparamétereket tartalmaz. Külső hangbank nem szükséges. Egy MIDI-fájlban egyszerre 24 hang szólhat. A nyolc effektushely és a külön zenecsatorna változatlanul elérhető.

A programváltás csatornánként csak a következő leütésekre hat. A dobokat a 35–81 közötti hangszámok indítják. A lecsengés a billentyű felengedése után is folytatódik, a zárt lábcin elnémítja a nyitottat. A hangszínek szintetikus közelítések. A pitch bend, a SysEx és a további bankok kezelése még hiányzik.

Az [AudioDemo](examples/engine2d/AudioDemo.sun) az Orbit négysávos változatát ismétli. A vibrafont elektromos zongora váltja, basszusgitár és dobok kísérik. A bal és jobb nyíl a zenét, a le és fel nyíl az effekteket szabályozza. Az Esc kilép.

~~~powershell
mingw32-make windows
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\AudioDemo.sun
~~~

A [Windows x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/50913959885) során mind a 175 hang külön MIDI-fájlból dekódolva mérhető és egymástól eltérő PCM-jelet adott. A teszt ellenőrizte a programok csatornánkénti függetlenségét, a dobok lecsengését, az egymást elnémító lábcineket és a CC120 némítást. Sikeres volt az ismétlés, a két hangerő, az AudioDemo futtatása és bezárása, a hat gazdaadapterteszt, a 37 modul 61 futtatása és az önfordítási fixpont. A fizikai hangkimenet kézi Windows 11-próbája még hátravan.

## Sunless · M8.5 lezárva · MIDI és háttérzene · 2026-12-21

A [hangmotor](docs/engine_2d.md) a nyolc hangeffekt mellett külön zenecsatornán ismétel MIDI-, WAV- vagy Ogg Vorbis-mintát. A `std.console.audio.Loop` az elejétől indítja a zenét, a `StopMusic` az effektek megszakítása nélkül állítja le. A `MusicVolume` és az `SfxVolume` egymástól függetlenül állítható 0–100 százalék között, lejátszás közben is.

Az [AudioDemo](examples/engine2d/AudioDemo.sun) az Orbit című háromsávos MIDI-mintát ismétli. Balra és jobbra a zene, lefelé és felfelé az effektek hangereje változik. Az A, S, D és a Space továbbra is megszólaltatja a korábbi hangokat. Az Esc kilép.

~~~powershell
mingw32-make windows
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\AudioDemo.sun
~~~

Az SMF 0 és 1 fájlokat a motor betöltéskor alakítja 22 050 Hz-es monó PCM-mé. A beépített szintetizátor 16 hangot kezel, három hangszínt kínál és követi a tempóváltásokat. A 8 MiB-os korlát a forrásra és a dekódolt hangra külön érvényes. A MIDI időtartama így körülbelül 190 másodpercig terjedhet. Az SLB4 formátum és az önfenntartó fordító változatlan.

A [Windows x64 tesztfutás](https://github.com/Ny00oo/sunlesslang/actions/runs/50911168839) mintánként ellenőrizte az ismétlés kezdetét és a két hangerőt. A demó egy teljes zenei cikluson túl futott, majd szabályosan bezárult. A hibás és túl hosszú MIDI-fájlok, a jogosultságok, a hat gazdaadapterteszt, a 37 modul 61 futtatása és az önfordítási fixpont ellenőrzése sikerült. A CI a kevert PCM-adatokat ellenőrzi. A hangszórós Windows 11-próba még hátravan.

## Sunless · M8.4 lezárva · Többszólamú hang, WAV és Ogg Vorbis · 2026-12-21

A [std.console.audio](docs/engine_2d.md) Load, Play, Stop és Unload műveleteivel nyolc hangminta kezelhető. A WinMM keverő egyszerre legfeljebb nyolc szólamot játszik le, beleértve a korábbi Tone hívásokat is. Az új kérés foglalt keverőnél false értékkel tér vissza. A PCM WAV és az Ogg Vorbis fájlokat a motor memóriából dekódolja. A bemenet és a dekódolt PCM külön-külön legfeljebb 8 MiB mintánként.

Az MSYS2 UCRT64 fordításhoz szükséges a `mingw-w64-ucrt-x86_64-libvorbis` csomag. A kész Windows-csomag tartalmazza az [AudioDemo](examples/engine2d/AudioDemo.sun) két mintáját és a statikusan linkelt hangkönyvtárak licenceit.

~~~powershell
mingw32-make windows
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\AudioDemo.sun
~~~

Az A, S és D külön indítja a három hangot, a Space együtt játssza le őket, az Esc kilép.

A [Windows x64 tesztfutás](https://github.com/Ny00oo/sunlesslang/actions/runs/50908426192) során a natív keverőteszt ellenőrizte a két formátum együttes lejátszását, a telítést, a szólamkorlátot és a nem blokkoló működést. Az AudioDemo tesztje lefedte a leállítást, a felszabadítást, a jogosultságokat és a hibás bemenetet. Sikeres volt a gazdaadapter hat tesztje, az önfordítási fixpont és a 37 modul 61 futtatása is. A CI a kevert PCM-adatokat ellenőrzi. A fizikai hangkimenet kézi Windows 11-próbája még hátravan.

## Sunless · M8.3 lezárva · Egér és hanghatások · 2026-12-21

Az [Arena](examples/engine2d/Arena.sun) ütője a bal egérgomb nyomva tartásakor a kurzort követi. A gomb felengedésekor a nyilak és a WASD azonnal használhatók. A jobb egérgomb és a Space gyorsít, az R új kört indít, az Esc kilép.

~~~powershell
mingw32-make windows
.\sunless.exe --steps 0 --allow console.write run examples\engine2d\Arena.sun
~~~

A [std.console.media](docs/engine_2d.md) négy művelete a MouseX, MouseY, Button és Tone. A gazda csak a fókuszban lévő ablak ügyfélterületén követi az egeret. Az Arena az ütőtalálatot 880 Hz, a falról pattanást 440 Hz, a labdavesztést 165 Hz frekvenciájú hanggal jelzi.

A WinMM-et használó munkaszál 16 kHz-es, 16 bites monó PCM-jelet készít. A Tone egyetlen függő kérést tárol. Az új hang megszakíthatja az előzőt. A visszatérési érték a kérés átvételét jelzi. A hangeszköz hiánya nem akadályozza a játékot.

## Windows-ellenőrzés

A [Windows Server 2022 x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/50905029396) MinGW-w64 fordítása 0 hibát és 0 fordítói figyelmeztetést adott.

| Próba | Eredmény |
| --- | --- |
| [Natív bemenet és hang](tests/win_engine.c) | Koordináták, két gomb, ügyfélterület elhagyása, fókuszvesztés, PCM-minták és nem blokkoló lejátszás ellenőrizve. |
| [Arena](tests/m8.ps1) | Egérkövetés, három hangesemény, ütközés, pontszám, újraindítás sikeres. 60 képkocka 1000 ms alatt. |
| Kompatibilitás | A változatlan Pulse, Frame és SpriteDemo sikeresen lefutott. |
| Regresszió | 6 gazdateszt, 37 referenciamodul, 61 futás és az önfordítási fixpont sikeres. |

A teszt ablaküzeneteket küld a saját ablakának. A fizikai hangkimenetet és a Windows 11-es kézi játékpróbát nem ellenőrzi.

## Sunless · M8.2 lezárva · RGBA8 sprite és képernyőfelirat · 2026-12-21

A [SpriteDemo](examples/engine2d/SpriteDemo.sun) a [ship.slas](examples/engine2d/data/ship.slas) textúrát egyszer olvassa be, majd a 16 × 16 pixeles űrhajót 64 × 64-es méretben rajzolja a mozgó csillagmezőre. A WASD mozgat, a Space gyorsít, az Esc kilép. A felső sávban az aktuális állapot jelenik meg.

~~~powershell
mingw32-make windows
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\SpriteDemo.sun
~~~

A [std.console.draw](docs/engine_2d.md) két műveletet ad a meglévő GDI-háttérpufferhez. A Sprite a kölcsönzött RGBA8 bájtokból felülről lefelé tárolt, előre beszorzott alfájú BGRA-képet készít és AlphaBlend segítségével méretezi. A Label UTF-8 szöveget fogad, majd átlátszó háttérrel, TextOutW hívással rajzol. A VM ellenőrzi a szignatúrákat és a jogosultságokat. A nyers puffer felső korlátja 8 MiB. A demó az 1052 bájtos SLAS v1 mintaprofilra szűkíti a beolvasást.

## Windows-ellenőrzés

A [Windows Server 2022 x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/50901422866) MinGW-w64 fordítása 0 hibát és 0 fordítói figyelmeztetést adott.

| Próba | Eredmény |
| --- | --- |
| [Natív képpontteszt](tests/win_engine.c) | Sorirány, csatornasorrend, alfa, nagyítás, rajzhatárok és átlátszó felirat rendben. |
| [SpriteDemo](tests/m82.ps1) | A korlátozott futás és az interaktív ablak bezárása sikeres. A VM megtagadta a hiányzó jogosultságokat igénylő hívásokat. A betöltő nyolc hibás fejlécet elutasított. |
| Kompatibilitás | A változatlan Pulse, Frame és Arena sikeresen lefutott. |
| Regresszió | 6 gazdateszt, 37 referenciamodul, 61 futás és az önfordítási fixpont sikeres. |

## Sunless · M8.1 lezárva · Arena · 2026-12-21

Az [Arena](examples/engine2d/Arena.sun) minden sikeres visszaütésért egy pontot ad. Ha a labda eléri a pálya alját, a mozgás megáll, és a számláló középen mutatja a végeredményt. Az **R** játék közben és a kör végén is visszaállítja a kezdőhelyzetet és a nulla pontot. A nyilak vagy a WASD mozgatják az ütőt, a Space gyorsít, az Esc kilép.

~~~powershell
.\sunless.exe --steps 0 --allow console.write run examples\engine2d\Arena.sun
~~~

A játék Sunless-kódban számolja ki a labda és a mozgó ütő találkozási idejét. A lefelé tartó labda az ütő felső éléről pattan vissza. A számláló a meglévő Rect művelettel rajzolja a számjegyeket. A Windows-adapter a rövid R-leütéseket is megőrzi egy képkockára. A [motorreferencia](docs/engine_2d.md) tartalmazza a részletes szabályokat.

## Windows-ellenőrzés

A [Windows Server 2022 x64 teszt](https://github.com/Ny00oo/sunlesslang/actions/runs/50897659536) sikeresen lefutott. A MinGW-w64 fordítás 0 hibát és 0 fordítói figyelmeztetést adott.

| Próba | Eredmény |
| --- | --- |
| Smoke és Rally | Pályahatárok, mozgó ütő, hosszú képkocka, egyszeri pontozás, kihagyott labda, végeredmény és újraindítás rendben. |
| Timed és run | A GDI-próba 60 képkockát 1000 ms alatt teljesített. Ellenőrizte a 9-ről 10-re váltást, kirajzolta a kétjegyű pontszámot, a végeredményt és az új kört. Az ablak bezárásakor a program szabályosan kilépett. |
| Bemenet | 11 billentyű, fókuszváltás, rövid R-leütés és nyomva tartás rendben. |
| Regresszió | Pulse és Frame sikeres, 6 gazdateszt, 37 referenciamodul és 61 futás sikeres. Az önfordítási fixpont változatlan. |

A tesztek a játékállapotokat és a GDI-hívások sikerét ellenőrzik. Képpontonkénti kép-összehasonlítást nem végeznek.

## Sunless · M8.0 lezárva · Engine 2D · 2026-12-21

Az [Arena](examples/engine2d/Arena.sun) a beágyazott Sunless fordítóval és a Windows GDI-adapterrel fut. A nyilak vagy a WASD mozgatják a türkiz ütőt, a Space gyorsít. Az Esc és az ablak bezárása tisztán kiléptet.

~~~powershell
mingw32-make windows
.\sunless.exe --steps 0 --allow console.write run examples\engine2d\Arena.sun
.\sunless.exe --allow console.write run demos\gdi\Pulse.sun
~~~

A [std.console.gfx](docs/engine_2d.md) műveletei a meglévő SLB4 konzolos gazdahívást használják. A VM külön ellenőrzi a Frame, Down és Rect aláírását, a paramétereket és a jogosultságot. A háttérpuffer képét egyetlen BitBlt jeleníti meg. A QueryPerformanceCounter méri az időt, a várakozási időzítő a 60 Hz-es ütemet célozza. Az Arena a lépésenkénti fizikai időt 100 ms-ra korlátozza. Az ablak fókuszvesztése törli a billentyűállapotot.

## Windows-ellenőrzés

A [Windows Server 2022 x64 futás](https://github.com/Ny00oo/sunlesslang/actions/runs/50895291209) MinGW-w64 fordítása 0 hibával és 0 fordítói figyelmeztetéssel zárult.

| Próba | Eredmény |
| --- | --- |
| [Arena](tests/m8.ps1) | Ablak nélküli fizika, jogosultság és ablakbezárás sikeres. 60 képkocka 1000 ms alatt. |
| [Natív bemenet](tests/win_engine.c) | 10 billentyű, fókuszvesztés, rajzhatárok és bezárás sikeres. A késleltetett képkocka 107 ms volt. |
| Kompatibilitás | A változatlan Pulse és Frame sikeres. 6 gazdateszt, 37 referenciamodul és 61 futás sikeres. |
| Önálló fordító | Az önfordítási fixpont és a verziózott driver változatlan. |

A teszt szintetikus ablaküzeneteket használ. A Windows 11-es kézi látványpróba és a fizikai billentyűzet külön ellenőrizhető.

## Sunless · M7.3 lezárva · GDI az önálló Windows CLI-ben · 2026-12-21

A **sunless.exe** a beágyazott fordítóval és a meglévő Win32 GDI-adapterrel futtatja a grafikus forrást. A két [példa](demos/gdi) a Windows-csomag része. Python és külön VM nélkül indíthatók.

~~~powershell
.\sunless.exe --allow console.write run demos\gdi\Pulse.sun
.\sunless.exe --allow console.write run demos\gdi\Frame.sun
~~~

A Pulse több képkockát rajzol, a Frame egyet. A `run` elfogadja a paraméter nélküli, I32 vagy `Result<Unit,IoError>` eredményű Main eljárást. Az Ok kilépési kódja 0, az Err kódja 1. Az `exec` továbbra is kiírja az eredményt. A GDI csak a saját futásakor létrehozott `.sunless_key` fájlt frissíti. A már létező fájlt érintetlenül hagyja.

A [Windows Server 2022 x64 ellenőrzés](https://github.com/Ny00oo/sunlesslang/actions/runs/50848527532) a `mingw32-make windows` fordítást, a [Python nélküli GDI-próbát](tests/m73.ps1) és a [konzolos VM elkülönítését](tests/m7_gdi.py) is tartalmazza. A két grafikus futás, a jogosultság megtagadása, a felülírásvédelem, a hibás koordináta és az ismeretlen GFX_ szöveg próbája sikeres. A hat gazdateszt, a 37 SLB4-modul összehasonlítása, a 61 futás és az önfordítási fixpont is változatlan eredményt adott. A képpontok látványát és a billentyűk kézi használatát a CI nem ellenőrzi.

[Windows-útmutató](docs/human/windows.md) · [GitHub Actions](.github/workflows/windows.yml)

## Sunless · M7.2 · Önálló Windows CLI · 2026-12-21

**A `sunless.exe build` és a `sunless.exe run` Python nélkül működik.** A [natív Windows-próba](https://github.com/Ny00oo/sunlesslang/actions/runs/50843581171) Windows Server 2022 x64 alatt futott. A Windows 11 az elsődleges célrendszer. A MinGW-w64 fordítás 0 hibát és 0 fordítói figyelmeztetést adott.

~~~powershell
mingw32-make windows
.\sunless.exe --allow console.write run examples\hello\src\App.sun
.\sunless.exe build compiler_sun\Driver.sun -o cli_driver.slb
.\sunless.exe verify cli_driver.slb
Get-FileHash cli_driver.slb -Algorithm SHA256
~~~

A `windres` közvetlenül a verziózott `compiler_sun/driver.slb` fájlból készít erőforrást. A C17-es [csomagoló](tools/cli/packer.c) az importokat a belépési modultól kezdve, mélységi sorrendben járja be. A [CLI](tools/cli/cli_cmds.c) a Compile művelethez külön olvasási és írási könyvtárat, 4 milliárd utasítást és 64 MiB-os kezelt memóriakeretet ad. A keletkező modul SHA-256 és VM-ellenőrzés után menthető új néven. Futás előtt a program visszakapja a felhasználó által megadott jogokat és kereteket.

| Ellenőrzés | Eredmény |
| --- | --- |
| Python nélküli hello és külön könyvtárba másolt EXE | Sikeres |
| Önálló CLI és a referencia SLB4-lenyomatai | 37/37 |
| Gazdatesztek, névszűrő, konzol és GDI | 6/6 gazdateszt és a külön próbák sikeresek |
| M7.1 regresszió, azonos kimenet és fájlhatás | 61/61 |
| Saját Driver.sun fordítása | OK SLB4, 413 028 bájt |

Az újrafordított driver SHA-256 értéke `5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7`. A [PowerShell-teszt](tests/m72.ps1) tiltott útvonalakat, meglévő célt, hibás bemenetet, jogosultság-visszaállítást és kis futási keretet is ellenőriz. A Git-indexből kikerültek a gyökérben lévő buildtermékek. A fordító és a példák verziózott bájtkódja megmaradt.

[Windows-használat](docs/human/windows.md) · [CI](.github/workflows/windows.yml)

## Előzmény · M7.1 · Natív Windows x64 validáció sikeres · 2026-12-21

A [GitHub Actions futás](https://github.com/Ny00oo/sunlesslang/actions/runs/50839034885) Windows Server 2022 alatt MSYS2 UCRT64 GCC 16.2.0-val felépítette a konzolos futtatót. Az ellenőrzött [forrásállapot](https://github.com/Ny00oo/sunlesslang/commit/0501eb5d8ad8f7e28f4f5b539554a9a7c87ad15bac7b6ba2920cffd43a28af4e) a tároló SHA-256 formátumához illeszkedő Git-letöltést használ.

A névszűrő, a hat gazdateszt, a sérült SLB4 elutasítása és a közvetlen konzol-visszaolvasás sikerült. Az önfordítás két új generációja bájtra egyezik a kiadott driverrel. A 37 példamodul lenyomata, valamint a 61 futás kilépési kódja, kimenete és fájlhatásai egyeztek az M6-referenciával. A csomagból a hello önállóan is lefordult és lefutott.

A futás eredményét a [natív jegyzőkönyv](docs/agent/m7-windows-x64.json) őrzi. A csomagolt konzolos változatban a GDI parancsértelmezés ki van kapcsolva. A grafikus kiterjesztést ez a próba nem minősíti. A [Windows-útmutató](docs/human/windows.md) tartalmazza a futtatási és ellenőrzési parancsokat.

## Előzmény · M7.1 · Windows gazdaadapter · 2026-12-15

A 0.7.0-s, önfenntartó [driver](compiler_sun/driver.slb) és az SLB4 formátum változatlan. Az M7.1 az önálló VM gazdarétegét érinti. A Linuxos C referencia projektbetöltője, benne a `realpath` hívás, kívül marad a Windows-builden.

- A [közös fájlrész](runtime/files.c) őrzi a 8 MiB-os műveleti korlátot, a tartományellenőrzést és a FileReader állapotvizsgálatát. Olvasáskor és íráskor is tiltott az abszolút útvonal, a meghajtójel, az UNC név, a visszaperjel, a kettőspont és a szülőkönyvtárba lépés.
- A [Windows-adapter](runtime/winhost.c) UTF-16 fájlnevekkel és natív fájlfogantyúkkal dolgozik. A következő útvonalelemet a rögzített könyvtárhoz képest nyitja meg, a reparse pointokat elutasítja. A WriteAll teljes írás és ürítés után, felülírás nélkül nevezi át az ideiglenes fájlt. A konzol a WriteConsoleW hívást, az átirányított kimenet bináris UTF-8 írást használ.
- A `make windows` cél MinGW-w64 esetén a `sunless-vm.exe` programot építi. A SHA-256 számítást Windows alatt a CNG végzi. A `tools/sunlessc.py` Windows alatt automatikusan az EXE-t választja.

## Ellenőrzés

| Linux x86-64 | Normál | ASan + UBSan |
| --- | ---: | ---: |
| M6 regresszió és önfordítás | 505/505 | 505/505 |
| M7.1 hordozható gazdatesztek | 6/6 | 6/6 |
| **Összesen** | **511/511** | **511/511** |

A LeakSanitizer ki volt kapcsolva. Az öt M6-jegyzőkönyv tartalma páronként egyezett. A driver mindhárom generációja ismét azonos lett, a SHA-256 érték `5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7`.

**A Windows-ellenőrzés határa** — MinGW-w64, Windows SDK és Wine hiányában a `make windows` a helyi C17 ellenőrzést futtatta. A kilenc fordítási egység a `_WIN32` ággal, tesztdeklarációkkal, 16 bites wchar_t típussal átment a szintaktikai ellenőrzésen és a tárgykód-generáláson. A részleges összelinkelés után nem maradt POSIX fájlműveletre mutató külső hivatkozás. A Windows névszűrő külön tesztje is sikerült. Windows EXE nem készült. A valódi MinGW-fejlécekkel végzett fordítás, a PE-linkelés, az NTFS-jogkezelés és a Windows-konzol működése még natív ellenőrzést igényel.

[Windows-útmutató](docs/human/windows.md) · [Hordozható tesztek](tests/m7_host.py) · [Névszűrés](tests/win_names.c) · [Tesztnapló](docs/test-results-M7.1.txt)

## Előzmény · Sunless 0.7.0 · M6 lezárva · 2026-12-15

**A Sunless fordító önfenntartó.** A [kiadott driver](compiler_sun/driver.slb) a [saját forrásából](compiler_sun/Driver.sun) bájtra azonos SLB4 modult készít. A `make selfhost` ezt a C induló fordító nélkül ellenőrzi. Az alapértelmezett `make` az önálló, C17-ben írt VM-et építi. A [Python gazdaadapter](tools/sunlessc.py) gyűjti össze a forrásokat és teszi közzé az ellenőrzött fájlt. A fordítási fázisokat a Sunless driver végzi.

## M6.4b · Fixpont

A [bootstrap-teszt](tests/m6_bootstrap.py) két tiszta munkakönyvtárban futott. Mindkét esetben a C referencia készítette a `driver1.slb` fájlt, az első generáció a `driver2.slb` fájlt, majd a második a `driver3.slb` fájlt. A második és harmadik generáció bájtról bájtra azonos. Az első generáció és a mellékelt driver is ugyanazt a 413 028 bájtot tartalmazza.

**SHA-256** `5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7`

| Ellenőrzés | Normál | ASan + UBSan |
| --- | ---: | ---: |
| M6.3-ig összegyűlt tesztek | 497/497 | 497/497 |
| M6.4a generátor | 5/5 | 5/5 |
| M6.4b keret, interfészek és fixpont | 3/3 | 3/3 |
| **Összesen** | **505/505** | **505/505** |

A LeakSanitizer ki volt kapcsolva. Az öt M6-jegyzőkönyv tartalma páronként egyezik a két módban. A második és harmadik generáció egymástól függetlenül fordította a példákat. A 42 forrásból 37 önálló modul és öt import volt. Mind a 37 bináris egyezett az azonos célprofilt használó C referencia eredményével. A 61 futásban egyezett a kilépési kód, mindkét kimeneti csatorna és a fájlhatás. Mind a nyolc mintaprojekt Main eredménye 0 volt. A fixpontteszt az 1000 generált függvényt is ellenőrizte mindkét driverrel.

Egy teljes önfordítás 2 204 683 230 VM-utasítást használt, a kezelt memória csúcsértéke 39 288 053 bájt volt. A külön kérhető `--compiler-budget` véges keretet biztosít a Compile hívásnak. Az általános futtatási korlátok és fájljogok változatlanok.

A C fordító opcionális induló és összehasonlítási referencia marad. A `make reference` építi a korábbi projekt-, diagnosztikai és célprofil-parancsokat biztosító `./sunless` programot. A teljes háromlépcsős ellenőrzéshez a `make bootstrap` automatikusan felépíti ezt a referenciát is.

[Útmutató](docs/M6.4b.md) · [Fixpont](docs/agent/m6-bootstrap.json) · [Példák](docs/agent/m6-emit-0.7.0.json) · [Tesztnapló](docs/test-results-0.7.0.txt)

## Előzmény · M6.4a · SLB4 generátor · 2026-12-15

A [Driver.Compile](compiler_sun/Driver.sun) végigviszi a forrást a lexeren, a parseren, a modul- és névfeloldáson, a típus-, hatás- és tulajdonellenőrzésen. A [generátor](compiler_sun/Emit.sun) és a [SHA-256](compiler_sun/Sha256.sun) tiszta Sunless kód. A végleges bájtlistát a `toBytes` alakítja át, majd a `std.fs.WriteAll` új fájlba írja. A [driver.slb](compiler_sun/driver.slb) a mellékelt 0.6.3-as C fordítóval újraépíthető.

**Normál és ASan + UBSan módban egyaránt 502 teszt sikeres** a korábbi 497 és az öt új teszt összesítése alapján. A LeakSanitizer ki volt kapcsolva. A végleges lexer-, parser-, szemantikai és emitter-jegyzőkönyvek páronként bájtra azonosak.

- A 42 példafájlból 37 önállóan fordítható, öt importált típus- vagy sablonmodul. Mind a 37 SLB4 fájl teljes tartalma egyezik az azonos célprofilra állított C emitterével. A VM mindegyiket elfogadta.
- A 33 közvetlenül meghívható modul 61 futásánál egyezett a kilépési kód, a standard és hibakimenet, valamint a létrehozott fájlok tartalma. Négy további modul műveleteit az őket importáló programokon keresztül vizsgáltuk. A C alapértelmezett SLB1–3 profiljai is részt vettek a futási összevetésben.
- Tíz további modulban 1000 generált I32 függvényt fordítottunk és futtattunk. Külön regressziós próba védi a generikus törzsön belüli helyi típusokat, a számhatárokat, a hibás forrás elutasítását és az írási jogosultságot.

A C fordító és a VM változatlan. Az alapértelmezett útvonal és a visszaállítási pont a 0.6.3-as kiadás. A gazda továbbra is egy fájlba gyűjti a forrásokat. **Az M6.4b feladata az önfordítási fixpontpróba.** Az M6.4a során ilyen próbát nem futtattunk.

[Használat és korlátok](docs/M6.4a.md) · [Differenciális teszt](tests/m6_emit.py) · [Gépi jegyzőkönyv](docs/agent/emit.json) · [Tesztnapló](docs/test-results-M6.4a.txt)

## Előzmény · 0.6.3 · M6.3

A teljes tesztsor normál és ASan + UBSan módban is 497 sikeres teszttel zárult. A köztes EOF számlálásának javítása után mindkét módban megismételtük a 25 érintett tesztet és a hat keretpróbát. A végleges jegyzőkönyvek bájtra azonosak.

A [névfeloldó](compiler_sun/Resolve.sun), a [típus- és hatásellenőrző](compiler_sun/Types.sun) és a [tulajdonellenőrző](compiler_sun/Ownership.sun) Sunless nyelven készült. A compiler_sun/checker.slb végrehajtható a fordító forrásai nélkül. A gazda a modulokat egy bemenetté gyűjti. Az M6.3 ellenőrző a saját forráscsomagját és a nyolc modulból álló motormintát is elfogadta.

Az összevetés 1244 esetet, 15 074 kifejezéstípust és 2550 kötéstípust vizsgál. A kompatibilitás a C induló profiljára, a dokumentált normalizálásra és az első diagnosztikára vonatkozik. A 0.6.2 kiadás a visszaállítási pont. Az M6.4 feladata az SLB4 bájtkód előállítása. A C fordító az alapértelmezett útvonalon marad.

[Használat és korlátok](docs/human/semantic.md) · [Átvételi eredmények](docs/M6.3.md) · [Gépi jegyzőkönyv](docs/agent/checker.json) · [Teljes tesztnapló](docs/test-results.txt)

## Előzmény · 0.6.2 · M6.2

A [parser](compiler_sun/Parser.sun), az [AST](compiler_sun/Ast.sun) és a [modulfeloldó](compiler_sun/Graph.sun) Sunless nyelven készült. Az önálló SLB4 modul a compiler_sun/parser.slb fájl. A C parser a normál fordításban változatlanul aktív. [Használat](docs/human/parser.md) · [Mérési határok](docs/M6.2.md) · [Részletes eredmények](docs/agent/parser.json)

A 1079 differenciális eset és a lexer 1139 bemenetének jegyzőkönyve normál és ASan + UBSan módban azonos. A const és az aszinkron nyelvtani alakok külön próbákat kaptak. A visszaállítási pont a Sunless-M6.1.zip. Az [M6 terv](docs/M6.md) következő lépcsője az M6.3 típus- és tulajdonellenőrző.

A [teljes tesztsor](docs/test-results.txt) mindkét módban 489 sikeres tesztet tartalmazott, ebből 480 korábbi és 9 új. A LeakSanitizer ki volt kapcsolva. A nyolc mintaprojekt lefutott és a 0.6.1 motorbájtkódjának regressziós eredménye változatlan.

## Előzmény · 0.6.1 · M6.1

A [Lexer.sun](compiler_sun/Lexer.sun) a teljes tokenizálást Sunless nyelven végzi. A [Driver.sun](compiler_sun/Driver.sun) csak az olvasási jogosultságot igényli. Az önálló SLB4 modul a compiler_sun/lexer.slb fájl. A C lexer a normál fordítás belépési útján változatlan referencia maradt. [Profilok és használat](docs/human/lexer.md) · [Átvételi eredmények](docs/M6.1.md) · [Tesztjegyzőkönyv](docs/agent/lexer.json)

A [tesztnapló](docs/test-results.txt) szerint Linux x86-64 rendszeren 472 korábbi és 8 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. A C-kompatibilis profil 1135 bemeneten bájtra egyezett, a két futtatási mód jegyzőkönyve azonos. A specifikációs profil külön kezeli a Unicode escape-eket, a többbájtos szöveg oszlopát és a nyers vezérlőkaraktereket. Mind a nyolc mintaprojekt lefutott. A 0.6.0 SLB2 motor moduljának teszteredménye változatlan.

A visszaállítási pont a Sunless-M6.0.zip. Az M5 a 0.5.8 kiadással lezárult. A következő lépcső az [M6.2 parser és AST](docs/M6.md). A lexer a Begin és Next eljárásokkal a forrás másolása nélkül is használható. A 0.4 nyelvi kiadás és az SLB formátum változatlan.

## Előzmény · 0.6.0 · M6.0

Az M5 motorpéldája a 0.5.8 (M5.8) állapottal lezárult. M5.9 nem készül. A motorpélda a regressziós próbák része marad. Az [M6 terv](docs/M6.md) szerint a következő lépcső az M6.1, a Sunless nyelven írt lexer és a C lexer differenciális ellenőrzése.

Az M6.0 a C17 induló fordítót és a VM-et bővíti. Az új std.fs.WriteAll önálló fs.write hatást és --allow-write DIR engedélyt igényel. A List<T> tulajdonolt dinamikus tömb, az at ellenőrzött Copy elemet ad vissza Option értékben. A toBytes a List<U64> bájtonkénti átalakítását végzi. [Használat](docs/human/bootstrap.md) · [Biztonság](SECURITY.md) · [SLB4](spec/bytecode/slb4.md)

A [tesztnapló](docs/test-results.txt) szerint Linux x86-64 rendszeren 460 korábbi és 12 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. A nyolc mintaprojekt sikeres, a 0.5.8 motor SLB2 moduljának jelentése változatlan. A std.fs új eljárása megváltoztatta a függő modulok lenyomatát. A regress-resource.json jelentés újragenerálva. A [306 bájtos próba](docs/agent/bootstrap.json) a 0.5.8 referenciából származó SLB4 modult egy Sunless listából állította össze újra. Hat bemeneten egyezett az eredeti és a kiírt modul futása, normál és sanitizeres VM-en is.

Az induló referencia a Sunless-M5.8.zip. Az új alapműveletek referenciája a Sunless-M6.0.zip. A nyelvi kiadás továbbra is 0.4. A listák és a fájlírás új SLB4 kódjait a 0.6.0 futtató kezeli. D1–D5 változatlan, D6 és D7 nyitott.

## Előzmény · 0.5.8 · M5.8 · M5 lezárva

Az [M5.8 terv](docs/M5.8.md) alapján a [Rolling.Step](examples/engine/src/Rolling.sun) egy képkockával lépteti a hatállapotú ablakot. A Replay.Advance nyilvános lett. A Restore, Revise és Push már minden legalább 6 értékű U64 végsorszámmal működik, ha a kért művelet belefér a számláló tartományába. A StepFrames bemutató a hat kezdőlépéshez legfeljebb 96 egyedi lépést ad. [Útmutató](docs/human/step.md) · [Mérések](docs/human/step-results.md) · [Gépi API](docs/agent/step-api.json)

A [tesztnapló](docs/test-results.txt) szerint Linux x86-64 rendszeren 453 korábbi és 7 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. A 216 üzemmódhármas és a 96 köztes próba mellett ellenőriztük a sérült láncot, a számlálóhatárt és a hibás képkockákat. A VM mért csúcsa az egyedi léptetésnél 30, 54 és 102 képkockánál 12 288 bájt volt. Három Step 21 ütemezőhívást, egy Push kilencet igényelt. A kilenc regressziós csomag összesen 100 sikeres motorpróbát tartalmaz. Mind a nyolc mintaprojekt lefutott. Az M5.7 SLB2 modul gördülő előzménytárának jelentése változatlan. A visszaállítási pont a Sunless-M5.7.zip. A nyelvi kiadás továbbra is 0.4, az SLB formátum változatlan. Az M4 az M4.23 lépéssel lezárult. D1–D5 változatlan, D6 és D7 nyitott.

## Előzmény · 0.5.7 · M5.7

Az [M5.7 terv](docs/M5.7.md) alapján elkészült a [Rolling modul](examples/engine/src/Rolling.sun). A Window hat képkockát tesz elérhetővé. A Push három lépéssel halad előre. A Restore és a Revise globális U64 sorszámot vár. A RollingFrames bemutató legfeljebb 32 bővítést végez. [Útmutató](docs/human/rolling.md) · [Mérések](docs/human/rolling-results.md) · [Gépi API](docs/agent/rolling-api.json)

A [tesztnapló](docs/test-results.txt) szerint Linux x86-64 rendszeren 446 korábbi és 7 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. A 96 kombináció mellett a tesztek a sorszámkimerülést, a sérült láncot, a sikertelen műveletek változatlan célállapotát és a módosítás későbbi hatását vizsgálják. A VM mért csúcsa 30, 54 és 102 képkockánál 12 144 bájt volt a legutolsó jelenet visszaolvasásakor. A nyolc regressziós csomag összesen 88 sikeres motorpróbát tartalmaz. Mind a nyolc mintaprojekt lefutott. Az M5.6 SLB2 modul láncjelentése változatlan. A visszaállítási pont a Sunless-M5.6.zip. A nyelvi kiadás továbbra is 0.4, az SLB formátum változatlan. Az M4 az M4.23 lépéssel lezárult. D1–D5 változatlan, D6 és D7 nyitott.

## Előzmény · 0.5.6 · M5.6

Az [M5.6 terv](docs/M5.6.md) alapján a [Replay](examples/engine/src/Replay.sun) két felvételt kapcsol össze. Az Extend az első végállapotából indítja a másodikat, a CheckChain a közös állapotot és a két történetet ellenőrzi. A Revise egy megadott bemenetet cserél ki és hatását a hatodik lépésig újraszámolja. A ChainFrames parancssori példa a két történetet és a diagnosztikát adja vissza. [Útmutató](docs/human/chain.md) · [Próbák](docs/human/chain-results.md) · [Gépi API](docs/agent/chain-api.json)

A [tesztnapló](docs/test-results.txt) szerint Linux x86-64 rendszeren 439 korábbi és 7 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. A 216 kombináció mellett a tesztek az eltérő órát és generációt, a sérült felvételeket, a hibás képkockasorszámot és a túlcsordulást is vizsgálják. A hét regressziós csomag összesen 76 sikeres motorpróbát tartalmaz. Mind a nyolc mintaprojekt lefutott. Az M5.5 SLB2 modul visszaállítási jelentése változatlan. A visszaállítási pont a Sunless-M5.5.zip. A nyelvi kiadás továbbra is 0.4, az SLB formátum változatlan. Az M4 az M4.23 lépéssel lezárult. D1–D5 változatlan, D6 és D7 nyitott.

## Előzmény · 0.5.5 · M5.5

Az [M5.5 terv](docs/M5.5.md) alapján a [Replay](examples/engine/src/Replay.sun) két új eljárást kapott. A Restore átmásolja a kiválasztott jelenetet. A Rollback a megőrzött lépéseket új folytatással egészíti ki, és az elejétől újrajátszva ellenőrzi az ágat. A CLI belépési pontja RollbackFrames. A három képkockás, memóriában tárolt felvételhez négy visszaállítási pont tartozik. [Útmutató](docs/human/rollback.md) · [Próbák](docs/human/rollback-results.md) · [Gépi API](docs/agent/rollback-api.json)

A [tesztnapló](docs/test-results.txt) szerint Linux x86-64 rendszeren 432 korábbi és 7 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. A 144 kombináció mellett a tesztek sérült mentést, hibás sorszámot, túlcsordulást és a generációk visszaállítását is vizsgálják. A hat regressziós csomag összesen 64 sikeres motorpróbát tartalmaz. Mind a nyolc mintaprojekt lefutott. Az M5.4 SLB2 modul visszajátszási jelentése változatlan. A visszaállítási pont a Sunless-M5.4.zip. A nyelvi kiadás továbbra is 0.4, az SLB formátum változatlan. Az M4 az M4.23 lépéssel lezárult. D1–D5 változatlan, D6 és D7 nyitott.

## Előzmény · 0.5.4 · M5.4

Az [M5.4 terv](docs/M5.4.md) alapján elkészült a [Replay](examples/engine/src/Replay.sun). A felvétel az induló jelenetet, a három bemenetet és minden képkocka teljes állapotát és ütemezési tervét tartalmazza. A ReplayFrames megismétli a futást, a CompareReplay két bemenetsorozat eredményeit veti össze. A felvétel három lépésre korlátozott, memóriában él. [Útmutató](docs/human/replay.md) · [Próbák](docs/human/replay-results.md) · [API](docs/agent/replay-api.json)

A [tesztnapló](docs/test-results.txt) szerint Linux x86-64 rendszeren 425 korábbi és 7 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. A tesztprogram a hat bemutató üzemmód 216 hármasát vizsgálta rögzített időlépésekkel. Ellenőrizte az átmeneti eltéréseket, a tervhibákat és a folytatást túlcsordulás után. Az öt motorpróba-csomag összesen 52 sikeres esetet tartalmaz. Mind a nyolc mintaprojekt lefutott, az M5.3 SLB2 modul ütemezési jelentése változatlan. A visszaállítási pont a Sunless-M5.3.zip. A nyelvi kiadás továbbra is 0.4, az SLB formátum változatlan. Az M4 az M4.23 lépéssel lezárult. D1–D5 változatlan, D6 és D7 nyitott.

## Előzmény · 0.5.3 · M5.3

Az [M5.3 terv](docs/M5.3.md) alapján elkészült a [Scheduler](examples/engine/src/Scheduler.sun). A PlanFrame csak a sorrendet vizsgálja, a RunFrame végrehajtja a képkockát is. Az ütemező egyszálú, három rögzített feladathelyet és négy műveletet kezel. A jelenetben két entitáshely van. [Használat és korlátok](docs/human/scheduler.md) · [Próbák](docs/human/scheduler-results.md) · [Gépi API](docs/agent/scheduler-api.json)

A [tesztnapló](docs/test-results.txt) szerint Linux x86-64 rendszeren 419 korábbi és 6 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. A tesztprogram 64 feladathármas és 27 élkombináció mindegyikét összevetette a hat lehetséges sorrend alapján számoló referenciával. A motor négy regressziós csomagja összesen 40 sikeres esetet tartalmaz. Mind a nyolc mintaprojekt lefutott. Az M5.2 SLB2 modul komponensjelentése változatlan. A visszaállítási pont a Sunless-M5.2.zip. A nyelvi kiadás továbbra is 0.4, az SLB formátum változatlan. M4 lezárva az M4.23 lépéssel. D1–D5 változatlan, D6 és D7 nyitott.

## Előzmény · 0.5.2 · M5.2

Az examples/engine/src/Components.sun a pozíciókat és a sebességeket két külön tárolóban kezeli. Az Entity.sun közös kiosztást és generációellenőrzést ad a Live és az új Bare állapotnak. A Filter és Reuse a két új próba. A terv a docs/M5.2.md, a visszaállítási pont a Sunless-M5.1.zip. A nyelvi kiadás 0.4 maradt, az SLB formátum változatlan. Az Entity.Slot teljes mintavizsgálatát a Bare ággal kell bővíteni.

A docs/test-results.txt szerint Linux x86-64 rendszeren 412 korábbi és 7 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. Nyolc projekt és az M5.1 modul is lefutott. Az engine, entities és components csomagok rendre 11, 8 és 8 sikeres esetet tartalmaznak. A tests/components.py két helyen 16 kombinációt, a leválasztást, ismételt csatolást, érvénytelen azonosítókat és a hibás képkocka teljes visszautasítását vizsgálja.

A docs/human/components.md a használatot és az érvényességi határokat, a docs/human/components-results.md a hívásszámokat tartalmazza. A tároló két helyes és egy jelenet folyamatos történetén belül érvényes. A nyilvános rekordok közvetlen szerkesztésétől a modul nem véd.

## Előzmény · 0.5.1 · M5.1

Az examples/engine/src/Entity.sun két helyet kezel Free, Live és Retired állapottal. A tárolón belüli azonosító indexet és U64 generációt tartalmaz. A Spawn, Find, Destroy és Step műveletek az M5.0 Motion és World moduljait használják. A Lifecycle és Recycle új belépési pontok. A terv a docs/M5.1.md, a visszaállítási pont a Sunless-M5.0.zip. A nyelvi kiadás továbbra is 0.4, az SLB formátum változatlan.

A docs/test-results.txt szerint Linux x86-64 rendszeren 403 korábbi és 9 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. Nyolc projekt és az M5.0 modul lefutott. A docs/agent/entities.json nyolc, a docs/agent/engine.json tizenegy sikeres regressziós esetet tartalmaz. Az ezer törléses mérés 1001-es generációt adott. Mindkét helyen külön ellenőriztük a generációkimerülést.

A docs/human/entities.md ismerteti a határokat. Az azonosító egy tároló folytonos történetére érvényes. A két hely kapacitáskorlát. Az új tároló külön érhető el, a korábbi világpróba működése megmaradt.

## Következő munkacsomag

M5.2 javaslatként válasszuk külön a komponenseket az entitások életciklusától. A cél a komponensek csatolása és leválasztása, a generáció ellenőrzése minden hozzáféréskor és a hiányos komponenskészletű entitások kihagyása a mozgásfrissítésből. A dinamikus tárolás és az ütemezés későbbi feladat. D1–D5 változatlan. D6 és D7 nyitott.

## Előzmény · 0.5.0 · M5.0

Az M4 az M4.23 kiadással lezárult. Az eredeti ütemterv önálló M5 helyett G1 és A2 munkát javasolt. A Sunless Engine célja alapján az M5 kezdete a G1 grafika nélküli motorpróbája. Az A2 és a teljes G1 későbbi feladat. A terv a docs/M5.0.md, a visszaállítási pont a Sunless-M4.23.zip.

Az examples/engine önálló Sunless projekt. A Motion két dimenzióban mozgat, a World két testet és két órát frissít egy lépésben, az App biztosítja a futtatható belépési pontokat. A nyelvi kiadás továbbra is 0.4. A fordító és a VM bájtkódformátuma változatlan. Az M4.23 forrástérképe és a v3 regressziós jelentés a motorpróbával is működik.

A docs/test-results.txt szerint Linux x86-64 rendszeren 394 korábbi és 9 új teszt sikeres normál és ASan + UBSan fordítással. A LeakSanitizer ki volt kapcsolva. Nyolc projekt és az M4.23 ResourceDemo modul lefutott. A docs/agent/engine.json 11 sikeres esetet rögzít. A tests/engine.py külön 48 képkockát hasonlít össze egy független számítással. A docs/human/engine-results.md a sorban előállított testek terhelési próbáját mutatja. Az ezeres eset nem tárol ezer egyidejű entitást.

## Következő munkacsomag

M5.1 javaslatként kezdődjön el az entitások életciklusának megvalósítása. A cél indexből és generációból álló azonosító, létrehozás, törlés, a régi azonosítók elutasítása és a generációkimerülés tesztje. A konfliktuskezelő ütemező és a dinamikus komponensraktár még nyitott. D1–D5 változatlan. D6 és D7 nyitott.

## Előzmény · 0.4.22 · M4.23 · M4 lezárva

A compiler/sourcemap.c a build-map parancshoz a ténylegesen fordított források és az elkészült SLB SHA-256 lenyomatát rögzíti. A tools/locate.py a v3 jelentés alapján ellenőrzi a forrásokat és a kereteket. A térkép külön fájl, az SLB formátum változatlan. A munkaterv a docs/M4.23.md. A visszaállítási pont a Sunless-M4.22.zip.

A [zárási jegyzőkönyv](docs/M4-close.md) rögzíti a teljesült feltételeket, a 381 korábbi és 13 új teszt eredményét és a korlátokat. Az M4 fejlesztési szakasz véget ért. Az M5.0 a G1 irányú grafika nélküli motorpróbával indul.

## Előzmény · 0.4.21 · M4.22

A runtime/vm.c a megszakítás pillanatában aktív keretekből készít strukturált hívási láncot. A SUNLESS_PROFILE=json-v2 és a regressziós --report-version 3 külön választható. A korábbi alapértelmezés, a nyelvtan és az SLB4 formátum változatlan. A munkaterv a docs/M4.22.md, a visszaállítási pont a Sunless-M4.21.zip.

## Előzmény · 0.4.20 · M4.21

A tools/regress.py alapértelmezett v2 jelentése a tools/output_diff.py segítségével külön jelzi a jelölt és az alapverzió kimeneti és hibakódbeli eltéréseit. A --show-diff rövid részleteket engedélyez. A --report-version 1 visszaadja a korábbi formátumot. A tesztcsomag, a nyelvtan és az SLB4 formátum változatlan. A munkaterv a docs/M4.21.md, a visszaállítási pont a Sunless-M4.20.zip.

## Előzmény · 0.4.19 · M4.20

A tools/regress.py verziónként egy modult készít elő és minden esetet külön VM-folyamatban futtat. A tools/compare.py előkészítő és végrehajtó függvényeit használja. A spec/profile/suite.schema.json és regression.schema.json a gépi szerződés. Az útmutató a docs/human/regress.md. A nyelvtan és az SLB4 formátum változatlan. A munkaterv a docs/M4.20.md, a visszaállítási pont a Sunless-M4.19.zip.

## Előzmény · 0.4.18 · M4.19

A tools/compare.py két .sun vagy .slb programot hasonlít össze a v1 VM-profil alapján. Azonos, sikeres futás esetén jelent költségkülönbséget. A gépi szerződés a spec/profile/compare.schema.json, az útmutató a docs/human/compare.md. A nyelvtan és az SLB4 formátum változatlan. A munkaterv a docs/M4.19.md, a visszaállítási pont a Sunless-M4.18.zip.

## Előzmény · 0.4.17 · M4.18

A runtime/vm.c az utasításokat, a megkezdett belső hívásokat és az aktív keretek csúcsát számolja. A SUNLESS_PROFILE=json a függvényenkénti számlálókat is közli. A séma a spec/profile/v1.schema.json, az útmutató a docs/human/profile.md. A nyelvtan és az SLB4 formátum változatlan. A munkaterv a docs/M4.18.md, a visszaállítási pont a Sunless-M4.17.zip.

## Előzmény · 0.4.16 · M4.17

A ResourceDemo App.SampleBalanced és Rows.Balanced eljárása egy megnyitással három oszlop színét adja vissza. A Rows.SelectRanges közös a SampleAdaptive eljárással. Az új stratégia 64 bájtos pixeladatkeretben minimalizálja a spec/api/balanced.json pontozását. A nyelvtan és az SLB4 formátum változatlan. A munkaterv a docs/M4.17.md, a visszaállítási pont a Sunless-M4.16.zip.

## Előzmény · 0.4.15 · M4.16

A ResourceDemo App.SampleAdaptive és Rows.Adaptive belépési pontja egy megnyitással és egy fejléc-ellenőrzéssel olvas három színt. A SampleRow változatlan. A megvalósítás Sunless nyelvű, a nyelvtan és az SLB4 formátum változatlan. A munkaterv a docs/M4.16.md, a visszaállítási pont a Sunless-M4.15.zip. A spec/api/adaptive.json és a fordító leírói alapján a tools/docs_adaptive.py frissíti a két dokumentációt.

## Előzmény · 0.4.14 · M4.15

A ResourceDemo új belépési pontjai a ReadRow, ReadSpan és SampleRow. A Rows és Texture modul Sunless nyelven kezeli az intervallumot és a három szín kiolvasását. A futtató a read_at_calls számlálót kapta. A nyelvtan és az SLB4 formátum változatlan. A terv a docs/M4.15.md fájlban olvasható. A visszaállítási pont a Sunless-M4.14.zip.

## Előzmény · 0.4.13 · M4.14

A std.file modul FileReader típusú olvasóval működik. A fordító és az SLB4 betöltő kezeli az Open, Size és ReadAt műveleteket. A ResourceDemo FileSize, TextureInfo és SamplePartial belépési pontja a fájl hosszát, a fejlécet és egy kiválasztott pixelt ad vissza. A terv a docs/M4.14.md fájlban olvasható. A visszaállítási pont a Sunless-M4.13.zip.

## Előzmény · 0.4.12 · M4.13

A std.fs.ReadRange beépített eljárás pontosan a kért bájtokat adja vissza vagy IoError hibát jelez. A compiler/emit.c a 46-os READ_RANGE utasítást használja. A runtime/verify.c a veremtípusokat, eredményt és hatásokat ellenőrzi. A runtime/files.c a ReadAll útvonalkezelését és az M4.12 VM-pufferét használja. A terv a docs/M4.13.md fájlban olvasható. A visszaállítási pont a Sunless-M4.12.zip.

## Előzmény · 0.4.11 · M4.12

A runtime/files.c közvetlenül a még nem megosztott Bytes adatterületére olvas. A runtime/values.c kezeli a 32 MiB-os VM-keretet, a foglalások átméretezését és hibánál a felszabadítást. A std.fs.ReadAll szerződése és a bájtkódformátum változatlan. A terv a docs/M4.12.md fájlban olvasható. A visszaállítási pont a Sunless-M4.11.zip.

## Előzmény · 0.4.10 · M4.11

A compiler/parser.c és ownership.c a ByteView típust a read paraméterekre és közvetlen match kötéseire korlátozza. A std.view öt műveletet kapott. A runtime/values.c kezeli a gyökérpuffer hivatkozását, a tartományokat és a számlálókat. A runtime/module.c és verify.c ellenőrzi az SLB4 új típusát és utasításait. A ResourceDemo Sample művelete elhagyja mindkét szeletmásolást. A terv a docs/M4.11.md fájlban található. A visszaállítási pont a Sunless-M4.10.zip.

## Előzmény · 0.4.9 · M4.10

Az examples/resource/src/Texture.sun a 2-es típusú SLAS v1 fájlok RGBA8 adatait értelmezi. Az App.LoadTexture és App.Sample az SLB4 modulból is indítható. A Texture.Pixel kölcsönzött pufferrel dolgozik. Az M4.9 általános betöltése változatlan. A munkaterv a docs/M4.10.md, a visszaállítási pont a Sunless-M4.9.zip.

## Előzmény · 0.4.8 · M4.9

Az examples/resource/src/Asset.sun a Resource.Inspect művelet eredményét Loading.State<Asset> értékké alakítja. A Payload tulajdonátadással továbbítja a bájtokat. Az App.Load és az App.ReadPayload az SLB4 modulból is indítható. A két példaprojekt azonos Loading.sun modult használ, külön modulgyökérben. A nyelvtan és a bájtkódformátum változatlan. A munkaterv a docs/M4.9.md fájlban olvasható. A visszaállítási pont a Sunless-M4.8.zip.

## Előzmény · 0.4.7 · M4.8

A típusparaméteres variant és record közös példányosítója a compiler/records.c fájlban működik. Minden ág mezőit behelyettesíti. A graph külön variantTemplates tömböt ad, a describe konkrét elrendezést mutat. A runtime/module.c a felhasználói variánsok típusargumentumait is ellenőrzi. Az M4.8 terve a docs/M4.8.md fájlban olvasható. A visszaállítási pont a Sunless-M4.7.zip.

## Előzmény · 0.4.6 · M4.7

A compiler/records.c deklarációnként és a rendezett típusargumentumok szerint tárolja a rekordpéldányokat. A generics.c helyettesíti a beágyazott típusokat. A mezők határozzák meg a Copy és Equatable tulajdonságokat. A graph és a describe gépi felületei a sablonokat, illetve az elrendezések típusargumentumait is megmutatják. A runtime/module.c ellenőrzi a konkrét rekordneveket. A terv a docs/M4.7.md fájlban olvasható. A visszaállítási pont a Sunless-M4.6.zip.

## Előzmény · 0.4.5 · M4.6

A compiler/parser.c típusparamétereket olvas és a konkrét műveletekhez új szintaxisfát épít. A compiler/generics.c kezeli a megkötéseket, a típushelyettesítést és a példányok újrafelhasználását. A compiler/data.c és resolve.c a konkrét futtatástól függetlenül ellenőrzi a sablonokat. A runtime/module.c támogatja a példányok kanonikus nevét. A VM továbbra is konkrét CALL utasításokat futtat. A munkaterv a docs/M4.6.md, a visszaállítási pont a Sunless-M4.5.zip.

## Előzmény · 0.4.4 · M4.5

A compiler/stdlib.c az std.bytes modul nyolc tiszta műveletét deklarálja. A compiler/parser.c és emit.c a beépített műveleteket a meglévő op felületen kapcsolja össze. A runtime/verify.c és values.c a típusokat és a bájttartományokat ellenőrzi. Az SLB4 utasításkészlete a 33–40 kódokkal bővült. A korábbi verziók bájtkódját a 0.4.4 betölti. A visszaállítási pont a Sunless-M4.4.zip. A terv a docs/M4.5.md fájlban olvasható.

## Előzmény · 0.4.3 · M4.4

A compiler/stdlib.c az std.fs modullal bővült. A fordító a Bytes típust tulajdonolt értékként kezeli. A runtime/files.c végzi a könyvtárhoz kötött Linux-olvasást, a runtime/values.c adja vissza a Result értéket. Az SLB4 külön ellenőrzi az olvasási hatást és a típusokat. Az M4.3 csomag a visszaállítási pont. A munkaterv a docs/M4.4.md fájlban olvasható.

## Előzmény · 0.4.2 · M4.3

A compiler/stdlib.c két beépített modult ad a fordítónak. A std.text három Sunless műveletet, a std.console egy gazdaadaptert tartalmaz. A hatásdeklarációt a fordító és az SLB3 ellenőrzője is vizsgálja. A konzolírást a gazda alapértelmezésben tiltja. A munkaterv a docs/M4.3.md fájlban található.

## Előzmény · 0.4.1 · M4.2

Elkészült a projektkezelés. A tools/project könyvtár tartalmazza a projektleíró olvasását, az automatikus felismerést, a Main szerződés ellenőrzését és a bájtkód közzétételét. A runtime/vm.c az alkalmazás eredményét kilépési kóddá alakítja. A fájlnévvel indított tesztparancsok továbbra is kiírják a visszatérési értéket. A terv a docs/M4.2.md fájlban olvasható.

## Előzmény · 0.4.0 · M4.1

Elkészült az egy forrásgyökér alatti modulok betöltése, a közvetlen aliasok, a pub határ ellenőrzése és az önálló bájtkódba kapcsolás. Az importgráf, a többfájlos hibajelentés és a célzott API-lekérdezés ugyanazt a forráspillanatot azonosítja sikeres betöltéskor. A munkaterv a docs/M4.1.md fájlban található.

## Előzmény · 0.3.1 · SLB2

Az M3 forrásprofilhoz elkészült az SLB2 lemezformátum. Az előző kiadás nyitott feladata, a forrás nélküli futtatás teljesült. A D1–D5 döntések változatlanok. A program továbbra is saját virtuális gépen fut.

## Változások

A compiler/lower.c a futtatási adatokat leválasztja a szintaxisfáról. A runtime/module.c a régi és az új fájlt is kezeli. A runtime/descriptors.c a típusos műveletek bemeneteit és kimeneteit ellenőrzi. A runtime/verify.c az elérhető végrehajtási utakon követi a verem típusait, az elérhető lokális helyeket és a lehetséges aktív címkéket. A runtime/values.c és vm.c a futás során közvetlenül a moduladatokat használja.

A korábbi M3 teszt, amely a build elutasítását várta, most fordítást, ellenőrzést és betöltött végrehajtást vár. A check2 továbbra is elutasítja az M3 forrást. Az eredeti examples/m2.slb változatlan, az M2 példa újrafordítása bájtra azonos kimenetet ad.

## Ellenőrzés

Linux x86-64, GCC 14.2.0. A docs/test-results.txt naplóban 12 M1, 16 M2, 18 M3 és 11 önálló modulpróba szerepel. Mind az 57 tesztcsoport átment normál, majd ASan és UBSan kiadásban. A teszt minden M3 végrehajtási próbájánál külön folyamatban összeveti a mentett és a közvetlen eredményt, a hibaüzenetet és az objektumszámlálókat. A nyolc minta-belépési ponthoz 11 bemenetsor készült, külön próba fut a tesztforrás törlése után. A sérült minták egy része újraszámolt SHA-256 lenyomatot kapott. A LeakSanitizer az előző fázisban tapasztalt környezeti korlát miatt ki volt kapcsolva. A teljes szivárgásmentesség és a platformok közötti hordozhatóság nem igazolt.
