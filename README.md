**Magyar** · [English](README_eng.md)

[**SUNLESS_AI_PROMPT.md – másolható játékfejlesztői puska**](SUNLESS_AI_PROMPT.md)

# Sunless Engine · M20.11

## Mik változtak M20 -ban?

- **M20.11** Nyolc animált SLS-effektus használható világpontokon vagy mozgó csontokon. A fegyvernyomvonal 16 ms-onként mintázza a mozgást. [Útmutató](docs/roadmap/M20.11.md) · [Arcana bemutató](examples/Arcana.sun)
- **M20.10** Az SLA1 idővonal hangokat, effekteket és találati zónákat időzít. A játék a képkockák között lezajlott eseményeket is sorrendben kapja meg. Állapotváltás előtt olvasd ki a függő jelzéseket. [Útmutató](docs/roadmap/M20.10.md) · [Impact bemutató](examples/Impact.sun)
- **M20.9** A karakterek nyolc animációs állapot között válthatnak. A motor kezeli a prioritást és a megszakítást, az új mozdulatot pedig az éppen látható pózból indítja. [Útmutató](docs/roadmap/M20.9.md) · [Vanguard bemutató](examples/Vanguard.sun)
- **M20.8** Az SLA1 animáció egyetlen .sun fájlba ágyazható. Több karakter használhatja ugyanazt a klipet saját időzítéssel. A játék lekérdezheti a két képkocka között történt eseményeket. [Útmutató](docs/roadmap/M20.8.md) · [Spellcast bemutató](examples/Spellcast.sun)
- **M20.7** A karakterrészek 2D csontvázhoz rögzíthetők. A gyermekcsontok követik a szülő mozgását, a motor a kulcsképkockák között kiszámítja a helyzetet és az elfordulást. [Útmutató](docs/roadmap/M20.7.md) · [Clockwork bemutató](examples/Clockwork.sun)
- **M20.6** Egy karakter 32 külön cserélhető részből épülhet fel. A testrészek, ruhák és fegyverek saját réteget, pozíciót és animációs képkockát kaphatnak. [Útmutató](docs/roadmap/M20.6.md) · [Wardrobe bemutató](examples/Wardrobe.sun)
- **M20.5** Az SLS1 képkockáiból a motor automatikusan atlaszt készít. Minden képkockának saját időtartama és origója lehet. Az animáció ismétlődhet vagy megállhat az utolsó képkockán. [Útmutató](docs/roadmap/M20.5.md) · [AtlasFlight bemutató](examples/AtlasFlight.sun)
- **M20.4** Az SLS1 színpalettákat, pixelsorokat, rétegeket és újrafelhasználható sablonokat kapott. A minták kivághatók, tükrözhetők, forgathatók és éles képpontokkal méretezhetők. [Útmutató](docs/roadmap/M20.4.md) · [PixelFox bemutató](examples/PixelFox.sun)
- **M20.3** Az `R.DefineSpriteAsync` és az `R.OpenSpriteAsync` az M19 betöltőjét használja. A képek párhuzamosan, prioritás szerint, akár képkockánként 64 soros lépésekben készülnek. [Útmutató](docs/roadmap/M20.3.md) · [Napfogyatkozás bemutató](examples/SpriteStream.sun)
- **M20.2** A `R.DefineSprite` és az `R.OpenSprite` segítségével a képek közvetlenül a `.sun` fájlban tárolhatók. Az azonos képek közös textúrát használnak. [Útmutató](docs/roadmap/M20.2.md) · [Lámpás bemutató](examples/VirtualSprite.sun)
- **M20.1** Az [SLS1 képformátum](docs/roadmap/M20.1.md) átlátszó RGBA8 sprite-okat és textúrákat készít szöveges rajzparancsokból. A `sls-check` ellenőrzi a méreteket és a munkakeretet, a `sls-rgba` kiírja a nyers képet. [Letölthető példa](examples/lantern.sls).

## Mik változtak M19 -ben?

### M19.18 – [M19 kiadás és offline AI Help](docs/roadmap/M19.18.md)

- A `--ai-guide threads` a szálkeretet és a VM-ek elkülönítését mutatja be. A nyolc új témával együtt 23 útmutató érhető el. Az [API- és VM-referencia](docs/agent/m19-api.md) öt modul 60 műveletét foglalja össze. A teljes gazda-API 1.11.0, a bájtkód SLB4.
- A kibontott Windows–Linux x64 csomag ellenőrzéséhez futtasd a `python -B tools/check_m19.py --package` parancsot. Linuxon először `sh Sunless.sh --version`, majd `python3 -B tools/check_m19.py --package` szükséges.

### M19.17 – [Többszálú referenciademók](docs/roadmap/M19.17.md)

- Négy önálló példa mutatja be a párhuzamos számítást, a prioritásos betöltést, a csempés rajzolást és a fizikai ütközéseket. A kibontott csomagban a `python tools/thread_demos.py --threads 4` paranccsal indíthatók. A Sunless Adventures integrációs próbája külső játékfájllal fut.

### M19.16 – [Többszálú teljesítménymérés](docs/roadmap/M19.16.md)

- Az offline mérőprogram a hidegindítást, a betöltést, a p95 képidőt, a csúcsmemóriát és a gyorsulást méri. A [Windows-kontroll](docs/benchmarks/m19.16-windows.json) hét szálbeállítást és 7560 képkockát tartalmaz. A [Zorin OS 18.1 referenciamérés](docs/benchmarks/m19.16-zorin-j4025.json) 2160 képkockáján a J4025 két szálon 49,12-ről 30,10 ms-ra csökkentette a 3D rajzolás p95 idejét. A 2D és az árnyékos jelenet egy szálon volt gyorsabb.

### M19.15 – [Szál- és erőforrás-profilozó](docs/roadmap/M19.15.md)

- A `SUNLESS_PROFILE=json-v3` beállítással mérhető a szálankénti CPU-terhelés, a feladatok sorban állása és végrehajtása, a szinkronizáció, a rajzolás, a memória és a gyorsítótár használata. A [grafikus példa](examples/ProfilerDemo.sun) eredményét a [jelentésolvasó](tools/engine_profile.py) összesíti.

### M19.14 – [Párhuzamos animációk és részecskeeffektek](docs/roadmap/M19.14.md)

- Az API 1.11.0 új `std.console.motion` modulja kötegenként legfeljebb 4096 animációt és 16 384 részecskét számol ki. A főszál bemeneti sorrendben kapja vissza a képkockákat, az interpolált értékeket, a fordulópontokat és a lejáratokat. [Futtatható példa](examples/ParallelMotion.sun)

### M19.13 – [Párhuzamos NPC-döntések és navigáció](docs/roadmap/M19.13.md)

- Az API 1.10.0 egyszerre legfeljebb 128 NPC döntését és A* útvonalát számítja ki rögzített térképen. A [64 szereplős példa](examples/ParallelNavigation.sun) új akadálynál ellenőrzi a következő lépést és újratervez.

### M19.12 – [Párhuzamos fizikai számítások és ütközésvizsgálat](docs/roadmap/M19.12.md)

- Az API 1.9.0 új std.console.physics modulja független 2D és 3D dobozokat mozgat közös, statikus akadályok között.
- A motor térbeli előszűrés után a teljes mozgási útvonalat vizsgálja. Azonos találati időnél az eredeti akadálysorrend dönt.
- A [ParallelPhysics.sun](examples/ParallelPhysics.sun) 128 test eredményét ellenőrzi. A natív méréshez a `vm-slices --bench-physics` parancs használható.

### M19.11 – [Párhuzamos világítás és árnyékok](docs/roadmap/M19.11.md)

- A motor a napfény árnyéktérképét sávokra osztja, a pontfények árnyékait kockaoldalanként dolgozza fel.
- A megvilágított háromszögek kisebb képernyőterületen is kihasználják a párhuzamos rajzolást. A meglévő profilok és szálbeállítások megmaradtak.
- A [LanternPass.sun](examples/LanternPass.sun) mozgó fényforrást és színes ellenfényt mutat be. A méréshez a `vm-slices --bench-lighting` parancs használható.

### M19.10 – [Párhuzamos 3D raszterizálás](docs/roadmap/M19.10.md)

- A szoftveres rajzoló a modellgeometriát és az UV-koordinátákat párhuzamosan készíti elő, majd 64 × 64 mintás csempéken dolgozik.
- Egy csempe színét és mélységét ugyanaz a szál írja. A rajzolási sorrend, a textúrák átlátszósága és a 2D feliratok megmaradnak.
- A [TiledGates.sun](examples/TiledGates.sun) beágyazott 3D kapukkal mutatja be a működést. A méréshez a `vm-slices --bench-tiles3` parancs használható.

### M19.9 – [Párhuzamos 2D rajzolás](docs/roadmap/M19.9.md)

- A nagy 2D műveleteket a motor 64 × 64 képpontos csempékre bontja. A rétegek sorrendje és az alfa-keverés megmarad.
- A [TiledSky.sun](examples/TiledSky.sun) példa a meglévő szálbeállításokkal fut. A kis műveletek és a vonalak továbbra is egyszálúak.
- Az új képegyezési teszt a sorvégi kitöltést is ellenőrzi. A teljesítményt a `vm-slices --bench-tiles` méri.

### M19.8 – [Fokozatos erőforrás-betöltés](docs/roadmap/M19.8.md)

- Az API 1.8.0-val kérésenként megadható, mikor és milyen prioritással induljon az előtöltés.
- A StreamBudget korlátozza a memóriahasználatot, a lépések számát és az indításra szánt időt. A gyorsítótár először a legrégebben elengedett elemet üríti.
- A [Streaming.sun](examples/Streaming.sun) megmutatja a prioritások és a gyorsítótár használatát. A régi programok alapértelmezett működése változatlan.

### M19.7 – [Aszinkron erőforrás-kezelés](docs/roadmap/M19.7.md)

- Az API 1.7.0 a háttérben készíti elő a textúrákat, modelleket és bájtpuffereket.
- Az azonos kérések egyetlen foglalást használnak. A főszál dönt az aktiválásról, és minden kérés külön visszavonható.
- Az [AsyncResources.sun](examples/AsyncResources.sun) a betöltést egy párhuzamos számítással együtt mutatja be.

### M19.6 – [Párhuzamos feladatok egyetlen .sun fájlból](docs/roadmap/M19.6.md)

- Az API 1.6.0 Job, Async, Parallel és Await műveletekkel futtat elkülönített I32-számításokat.
- A Status, Cancel és Release kezeli az eredményeket, a hibákat és a feladatok élettartamát.
- A [futtatható példa](examples/ParallelDemo.sun) egyszálú módban is ugyanazokat az összegeket ellenőrzi.

### M19.5 – [Elkülönített VM-kontextusok](docs/roadmap/M19.5.md)

- A vm-batch egy ellenőrzött SLB-modul tiszta I32 függvényét 1–32 bemenettel futtatja. Minden feladat saját vermet, lokális változókat és hibajelzést kap.
- A motor bemeneti sorrendben adja vissza a JSON-eredményeket. Egy hibás számítás mellett a többi eredménye is megmarad.
- A [ParallelVm.sun](examples/ParallelVm.sun) a négyzetösszeget számolja. A szokásos run és exec parancsok továbbra is sorosan működnek.

### M19.4 – [Szálbiztonság és szinkronizáció](docs/roadmap/M19.4.md)

- A natív motor rangsorolt mutexeket, atomi számlálókat, korlátos szemaforokat és újrahasználható szinkronizációs pontokat kapott.
- A szálak csak olvasható adatmásolatokat oszthatnak meg referenciaszámlálással és közös memóriakerettel.
- A --sync-info diagnosztika és a [SyncDemo.c](examples/SyncDemo.c) ellenőrzi a közös számítás eredményét és a memória felszabadítását.

### M19.3 – [Párhuzamos feladatütemező](docs/roadmap/M19.3.md)

- A natív ütemező három prioritási szintet és feladatfüggőségeket kezel. A szabad szálak közös sorokból veszik fel a munkát.
- A --jobs-info 65 feladat eredményét ellenőrzi. A --single-thread --jobs-info ugyanezt egy szálon futtatja.
- A [JobDemo.c](examples/JobDemo.c) négy tereprészlet eredményét összesíti. A .sun programok API-ja változatlan.

### M19.2 – [Natív munkaszálak](docs/roadmap/M19.2.md)

- A Windows- és Linux-motor az első natív számítási körhöz indítja el a munkaszálakat, majd újra felhasználja őket.
- A --threads 4 --pool-info két körben ellenőrzi a működést. A főszál is beleszámít a keretbe. Indítási hiba esetén a számítás sorosan folytatódik.
- A [PoolDemo.c](examples/PoolDemo.c) három egymást követő számítást mutat be. A .sun programok egyelőre sorosan futnak.

### M19.1 – [CPU-felismerés és szálkeret](docs/roadmap/M19.1.md)

- A --cpu-info megmutatja a folyamathoz elérhető magokat, logikai processzorokat és a kiválasztott keretet.
- A --threads auto, --threads N és --single-thread kapcsolóval választhatsz futtatási módot. A VM végrehajtása az M19.1-ben még egyszálú.
- A sunapps/CpuDemo.sun ugyanazt a számítást ellenőrzi minden beállítással. A Desktop fejlesztése az M18.9 RC1 állapotában szünetel.

## Mik változtak M18 -ban?

### M18.9 – [Sunless Desktop RC1](docs/roadmap/M18.9.md)

- A két x86-64 UEFI rendszerképet egy indító tartalmazza. A normál felbontás 1024×768, a --small kapcsolóval 800×600.
- A --verify a csomag épségét ellenőrzi. A --check-rc három QEMU-próbát futtat ideiglenes lemezeken, és külön mappába menti a jelentést.
- Az M18.8 felhasználói lemeze változatlanul használható. A fizikai referenciaindítás még nincs igazolva.

Python 3.10+, QEMU és OVMF mellett a `python3 Sunless-M18.9-RC1.pyz` indítja az asztalt.

### M18.8 – [Asztali eszközök](docs/roadmap/M18.8.md)

- Az F11 Tools panelen jegyzetelhetsz, számolhatsz és nyolc színnel rajzolhatsz. A Tab vált az eszközök között.
- Az F12 az aktív jegyzetet vagy rajzot menti. Az F8 fájlkezelőből megnyithatod az előnézetet, leállítás után TXT és PNG formátumba exportálhatsz.

### M18.7 – [Szabványos felhasználói adatformátumok](docs/roadmap/M18.7.md)

- Leállított asztal mellett a --import, --list és --export parancsokkal kezelheted a TXT, JSON, CSV, PNG, SLAS, WAV és AIFF fájlokat.
- Az F8 fájlkezelőben a V billentyűvel vagy a fájltípusra kattintva szövegrészletet, képet és hullámformát nézhetsz meg. A rendszer a meglévő dokumentumokat és exportcélokat védi a felülírástól.

### M18.6 – [Offline alkalmazásközpont](docs/roadmap/M18.6.md)

- Az F10 alkalmazásközpontban elindíthatod, előtérbe hozhatod vagy leállíthatod a négy beépített alkalmazást.
- A Squares mintát és egy helyi, legfeljebb 4096 bájtos natív SLB4 számítási modult telepíthetsz, futtathatsz, frissíthetsz és eltávolíthatsz. A rendszer a jóváhagyott frissítést mentés előtt ellenőrzi.

### M18.5 – [Rendszerbeállítások](docs/roadmap/M18.5.md)

- Az F9 vagy a felső SETTINGS gomb nyitja meg a beállításokat. Megváltoztathatod a hátteret, az egérmutató méretét és színét, az ablakárnyékokat, a billentyűzetes mozgatás és átméretezés lépésközét, valamint az induló alkalmazások számát.
- Az Enter ment, az Esc visszavon, az R előhívja az alapértékeket. A beállítások újraindítás után is megmaradnak, és nem foglalnak helyet a saját fájllistádban.

### M18.4 – [Natív fájlkezelő](docs/roadmap/M18.4.md)

- Az F8 vagy a felső FILES gomb nyitja meg a saját fájllistát. Rövid szövegeket írhatsz és szerkeszthetsz, a fájlokat másolhatod, átnevezheted és megerősítéssel törölheted.
- A mentések újraindítás után is megmaradnak a saját könyvtáradban lévő `.sunless/desktop-v1.raw` virtuális lemezen. A lista 8 fájlt és 8 MiB adatot kezel.

### M18.3 – [Asztali rendszerfelület](docs/roadmap/M18.3.md)

- Az F1 alkalmazásmenüből és a tálcáról közvetlenül elindíthatod az Orbit, Ridge, Swatch és Pulse alkalmazást. A már futó példányt előtérbe hozhatod vagy folytathatod.
- Az F7 megmutatja az asztalt, majd visszaállítja a korábban látható ablakokat. A felső sáv a megnyitott alkalmazások számát jelzi.

### M18.2 – [Elkülönített alkalmazások](docs/roadmap/M18.2.md)

- Az Orbit, a Ridge, a Swatch és a Pulse külön folyamatban fut, saját memóriával és rajzfelülettel. Egy virtuális processzor osztja meg közöttük az időt.
- A kis méretű ablak szünetel, visszaállításkor folytatódik. Ha egy alkalmazás hibázik vagy beragad, a többi tovább működik. F2-vel új példányt indíthatsz.

### M18.1 – [Grafikus kompozitor](docs/roadmap/M18.1.md)

- Az ablakok és a kurzor külön képfelületeket kaptak. A kompozitor az érintett területeket frissíti, a változatlan részeket kihagyja.
- Az ablakok árnyékot és lekerekített sarkokat kaptak. Az F6 az aktív ablak fedettségét váltja 100%, 80% és 60% között.

### M18.0 – [Natív Desktop és ablakkezelés](docs/roadmap/M18.0.md)

- Egyszerre négy mintaablakot nyithatsz meg az asztalon. Az Orbit, a Ridge, a Swatch és a Pulse az ablakok átfedését és a fókuszváltást mutatja be.
- Egérrel vagy billentyűzettel mozgathatod, átméretezheted, kis vagy teljes méretre állíthatod és bezárhatod az ablakokat.
- Az alsó sávban válthatsz az ablakok között, és visszahozhatod a kis méretre állított ablakokat. Az Esc visszavonja a folyamatban lévő húzást.

## Mi változott M17 -ben?

**M17.13 RC** – A [natív Console](docs/roadmap/M17.13.md) két offline
profilt, szülői PIN-jóváhagyást, időkeretet és a Square Quest játékot
tartalmazza. A QEMU-próba a `python3 Sunless-M17.13.pyz` paranccsal
indul, játékhoz add hozzá a `--play` kapcsolót. A fizikai J4025 és
UHD 600 ellenőrzés még nyitott.

**M17.12** – A [Live rendszer és virtuális telepítő](docs/roadmap/M17.12.md)
írásvédett USB-képről indul. A `--live` ideiglenes mentéseket használ,
a `--install` új virtuális rendszerlemezt készít, majd az USB nélkül
ellenőrzi az önálló indítást. Meglévő rendszerképet nem ír felül.

**M17.11** – A [natív hangkezelés](docs/roadmap/M17.11.md) rövid
jelzőhangokat ad a QEMU PC-hangszóróján. A `--show --sound 800 100`
induláskor és témaváltáskor jelez, az Esc megszakítja a hangot.
Az alapértelmezett indítás néma.

**M17.10** – A [natív Sunless VM](docs/roadmap/M17.10.md) elkülönített
folyamatban futtatja a tiszta SLB4 programok első részhalmazát.
A bemutató kiírja a négyzetösszeget, a saját modulokat a
`--module` kapcsolóval lehet kipróbálni QEMU-ban.

**[M17.9 · Natív HAL és C alapszolgáltatások](docs/roadmap/M17.9.md)**
A natív rendszer már a motor közös képkocka-, ablak- és mentési kódját
használja. A megjelenítés, az időzítés, a bevitel és a mentés ugyanazon
az ellenőrzésen megy át a gazdarendszeren és a QEMU-ban futó kernelben.

**[M17.8 · Feladatütemezés és folyamatelkülönítés](docs/roadmap/M17.8.md)**
A kernel külön címtérben futtatja a próbafolyamatokat. Az időzítő megszakítja
a végtelen ciklust, egy tiltott memóriaeléréskor pedig csak a hibázó feladat
áll le. A folyamatok ellenőrzött üzenetsorokon kommunikálnak.

**[M17.7 · Natív háttértár és mentési fájlrendszer](docs/roadmap/M17.7.md)**
A QEMU-bemutató külön VirtIO-lemezen megőrzi a választott látványt.
Újraindításkor a kernel a két mentés közül a legfrissebb ép példányt
tölti be. A profilok és alkalmazások külön tárhelyet kapnak.

**[M17.6 · PCI és USB](docs/roadmap/M17.6.md)**
A kernel bejárja a PCI-buszokat, és a QEMU xHCI vezérlőjén keresztül felismeri
a virtuális USB-egeret. A jobb alsó sarokban az USB HID felirat mutatja,
hogy a konfigurálás sikerült. A bemutató PS/2 vezérlése USB nélkül is működik.

**[M17.5 · Natív billentyűzet és egér](docs/roadmap/M17.5.md)**
A QEMU-ban futó kernelben már billentyűzettel és egérrel is válthatsz
a Dusk, Night és Aurora látvány között. A fókusz, a lenyomás és az aktív
választás külön jelzést kapott.

**[M17.4 – Natív grafikus képkimenet](docs/roadmap/M17.4.md)** – A Sunless kernel már saját képet rajzol az UEFI által átadott képpufferbe. A napfogyatkozást ábrázoló tesztkép 1024 × 768 és 800 × 600 felbontásban is ellenőrizhető. A kész QEMU-képet a `python3 tools/native_boot.py --image sunless.img --show` parancs jeleníti meg.

**[M17.3 – Megszakítások és időzítők](docs/roadmap/M17.3.md)** – A natív kernel kezeli a processzorkivételeket és az időzítő megszakításait. Monoton órát, várakozást, egyszeri és ismétlődő időzítőket kapott. A QEMU-próba megszakít egy aktív ciklust, felébreszti a várakozó processzort és ellenőrzi a váratlan hibák utáni leállást.

**[M17.2 – Fizikai és virtuális memória](docs/roadmap/M17.2.md)** – A kernel már 4 KiB-os lapokat foglal és szabadít fel. Saját laptáblái védik a kódot, az adatokat és a verem határát. A QEMU-próba memóriahiányt idéz elő, ellenőrzi a visszaadott lapok újrafelhasználását és öt valódi lapkivételt vizsgál.

**[M17.1 – Első natív kernelindítás](docs/roadmap/M17.1.md)** – A Sunless UEFI-betöltője QEMU-ban már átadja a vezérlést a saját x86-64 kernelnek. A 8 MiB-os tesztkép mindkét gépprofilon elindult. A kernel soros ellenőrzés után leáll. A játékokhoz továbbra is az M16.7 csomag használható.

**[M17.0 – A natív rendszer alapjai](docs/roadmap/M17.0.md)** – Elkészült a Console és a Desktop közös x86-64 kernelének terve, a [fenyegetési modell](docs/roadmap/M17.0-threats.md) és a [betöltő adatainak ellenőrzése](spec/native/boot-v1.md). A jelenlegi futtatható Windows és Linux csomag az M16.7.

## Mi változott M16 -ban?

**[M16.7](docs/roadmap/M16.7.md)** – A közös x64 csomagban Windows alatt a `sunlessapps.exe`, Linuxon a `./Sunless` indítja a közös `sunapps` mappa játékait. A [Beacon.sun](sunapps/Beacon.sun) a saját adataiból egy virtuális `tower.slm` modellt épít. A játék terjesztéséhez egyetlen fájl elég.

- **[M16.6 – OpenGL 3.3 Core Profile](docs/roadmap/M16.6.md)** · Windows alatt a `sunless.exe --renderer opengl --allow console.write run Game.sun` paranccsal választható. A `--renderer auto` megpróbálja az OpenGL-t, majd szükség esetén szoftveres módra vált. Kapcsoló nélkül a `--renderer software` marad érvényben.

- **[M16.5 – Bővíthető VM](docs/roadmap/M16.5.md)** · Megbízható saját játékhoz a `sunless --vm-unlimited --allow console.write run Game.sun` kikapcsolja a lépéskeretet, és igény szerint növeli az objektumtárat és a hívási vermet. A gép memóriája elfogyhat. A kapcsoló a kezelt játékok korlátait nem módosítja.

- **M16.4 mérési eredmény** · A [Zorin OS 18.1 gépen](docs/roadmap/M16.4.md) a Celeron J4025 és az UHD 600 mindkét idő- és memóriacélt teljesítette. Ez a hivatalos referenciahardver. Mind a 2160 képkocka belefért az időkeretbe.

- **[M16.4 – Hardvermérés](docs/roadmap/M16.4.md)** · Zorin OS-en a `python3 Sunless-M16.4.pyz` paranccsal indul a mérés. A Windows-csomag `hardware` könyvtárában a `py -3 -B hardware.py` parancs offline méri a 2D és 3D jelenetek képkockaidejét és csúcsmemóriáját. A jelentés külön jelöli az Intel Celeron J4025 / UHD 600 gépen és az egyéb gépeken végzett méréseket.

- **[M16.3 – Math Mage](docs/roadmap/M16.3.md)** · A Windows-csomagban található `packages/MathMage.sunapp` egy magyar nyelvű számolós játék. Írd be a varázskörben látható feladat eredményét, majd nyomj Entert. A helyes válasz tüzet, jeget, villámot vagy növényeket idéz meg. A bal és jobb nyíl választ nehézséget, a T az időmérést váltja. A játék helyben ment. Családi módban a szülő PIN-nel nézheti meg az eredményeket.

- **[M16.2 – Családi mód](docs/roadmap/M16.2.md)** · A Telepített játékok → Család menüben helyi szülői PIN-t, gyermekprofilokat, játékverziónkénti engedélyeket és napi időkeretet állíthatsz be. A profilok mentései elkülönülnek. A családi mód internet és online fiók nélkül működik. A korlátozások a Sunless játéktárára vonatkoznak.

- **[M16.1 – Offline játéktelepítés és mentések](docs/roadmap/M16.1.md)** · Az F2 vagy a kontroller Start gombja megnyitja a telepített játékokat. A Windows-csomagban a `packages/Lamps.sunapp` fájllal kipróbálható a telepítés. A kezelőben elindíthatod, szüneteltetheted, frissítheted és eltávolíthatod a játékokat. A négy mentési hely külön fájlba menthető és visszaállítható. A kezelőhöz Python 3.9+, Tk és a Windows Python Launcher szükséges.

- **[M16.0 – Teljes képernyős játékindító](docs/roadmap/M16.0.md)** · Indítsd el a Windows-csomagból a `sunlessconsole.exe` programot. Válassz a helyi játékok közül billentyűzettel, egérrel vagy XInput-kontrollerrel. Az Enter vagy az A gomb indít, az F11 ablakos nézetre vált. A játék bezárásakor a kijelölt játékhoz térsz vissza.

## Mi változott M15 -ben?

- **[M15.5 – Helyi AI-modellek összehasonlítása](docs/roadmap/M15.5.md)** · A mérőprogram hat Sunless-feladaton hasonlítja össze a kódmodelleket. Külön méri a fordítási és tesztsikert, a javítási köröket, az ismeretlen API-neveket, a válaszidőt és a memóriaigényt. A [mérési jelentés](docs/benchmarks/m15.5-qwen.json) modell nélkül is ellenőrizhető.

- **[M15.4 – Játékkészítés kérésből](docs/roadmap/M15.4.md)** · A `python tools/gamegen.py create "Kék kristálygyűjtő játék 6 pontig" Proba` szerkeszthető projektet készít és automatikusan teszteli. A helyi értelmező három játéktípust ismer. Egyedi ötlethez AI-feladatleírást és ellenőrzött válaszbeolvasást is ad. A csomag mentéséhez külön jóváhagyás szükséges.

- **[M15.3 – Automatizált ellenőrzés és csomagolás](docs/roadmap/M15.3.md)** · A `python tools/pipeline.py examples/templates/game/Lamps.sun` ellenőrzi a forrást, lefordítja és ellenőrzi a bájtkódot, majd ablak nélkül futtatja a teszteket. Az eredmény JSON. A `--output lamps.sunapp` kapcsolóval csak sikeres ellenőrzés után jön létre új csomag.

- **[M15.2 – Másolható sablonok](docs/roadmap/M15.2.md)** · A [Fénylánc](examples/templates/game) ötlámpás logikai játék, a [Napi lista](examples/templates/desktop) egérrel és billentyűzettel kezelhető feladatlista. Egy-egy forrásfájlt és csomagleírót tartalmaznak. A `sunless --ai-guide game` és a `sunless --ai-guide desktop` a módosításhoz ad segítséget.

- **[M15.1 – Feladatonkénti AI-útmutatók](docs/roadmap/M15.1.md)** · A `sunless --ai-guide list` felsorolja a témákat. A `sunless --ai-guide input` csak a bevitelhez szükséges lépéseket, példát és műveleteket írja ki. A [JSON-tárgymutató](docs/agent/tasks/index.json) a `sunless --ai-guide json` paranccsal is lekérdezhető.

- **[M15.0 – Géppel olvasható API](docs/roadmap/M15.0.md)** · A `sunless --api-json` és a `sunless-vm --api-json` ugyanazt a [katalógust](spec/api/catalog.json) adja vissza. A 14 szabványos modul 99 műveleténél lekérdezhető a paraméterek neve, sorrendje, típusa és átadási módja, a visszatérési típus és a szükséges hatás. A fordító és a futtatókörnyezet közös forrásból kapja ezeket az adatokat. API 1.4.0, SLB4.

## Mi változott az M14 -ben?

- **[M14.0 – Egységes bevitel](docs/roadmap/M14.0.md)** · A billentyűzet, az egér és négy XInput-kontroller gombjai közös akciókhoz rendelhetők. A játék külön érzékeli a rövid koppintást, a nyomva tartást és a felengedést. A szövegbevitel Unicode-kódpontokat ad. [Futtatható példa](docs/roadmap/InputDemo.sun) · API 1.3.0, SLB4.
- **[M14.1 – Újrafelhasználható vezérlők](docs/roadmap/M14.1.md)** · Szerkeszthető Unicode-névmező, gomb, görgethető lista és megerősítő párbeszédablak. A [WidgetDemo](examples/engine/src/WidgetDemo.sun) együtt mutatja be őket. API 1.4.0, SLB4.
- **[M14.2 – Elrendezés és navigáció](docs/roadmap/M14.2.md)** · Az űrlap rácsban rendezi el a vezérlőket. Tab billentyűvel és kontrollerrel is bejárható, világos és sötét témát kínál, és egyesíti a külön bevitt magyar ékezeteket az alapbetűkkel.
- **[M14.3 – Verziózott alkalmazáscsomag](docs/roadmap/M14.3.md)** · A .sunapp fájl egyesíti a bájtkódot, az erőforrásokat és a licencadatokat. A csomagoló a program elindítása nélkül ellenőrzi a Main jogosultságait, a korlátok érvényességét és a fájlok épségét.
- **[M14.4 – Alkalmazás-életciklus](docs/roadmap/M14.4.md)** · A .sunapp csomagok telepíthetők, indíthatók, felfüggeszthetők, folytathatók, leállíthatók, frissíthetők és eltávolíthatók. Indításkor a gazda ellenőrzi a jogosultságokat és érvényesíti a korlátokat. A frissítés megtartja a mentéseket.
- **[M14.5 – Biztonságos adatcsere](docs/roadmap/M14.5.md)** · A gazda ellenőrzi és átalakítja a TXT, PNG, SLAS, WAV, AIFF, JSON és CSV fájlokat. A leállított alkalmazások mentési helyein keresztül lehet adatot átadni és visszaolvasni, a kiválasztott könyvtár megosztása nélkül.

## Mi változott az M13 -ban?

- **[M13.0 – Játék-életciklus és rögzített időlépés](docs/roadmap/M13.0.md)** · A GameLoop 30, 60 vagy 120 Hz-en vezérli a szimulációt. A FixedGame a meglévő ütemezőt és visszajátszást használja. A két példa ellenőrzéséhez futtasd a `mingw32-make test-loop` parancsot (Linuxon `make test-loop`).
- **[M13.1 – Jelenetek és entitások](docs/roadmap/M13.1.md)** · Egy jelenet nyolc entitást kezel. A 2D transzformációk szülő–gyermek hierarchiát alkothatnak, a sebesség külön komponens. A jelenetváltás képkockahatáron érvényesül, és érvényteleníti a régi azonosítókat. Teszteléshez futtasd a `mingw32-make test-scenes` parancsot (Linuxon `make test-scenes`).
- **[M13.2 – 2D ütközések, triggerek és sugárvizsgálatok](docs/roadmap/M13.2.md)** · A motor a teljes mozgási szakaszon keresi az első akadályt, és az egy lépésen belüli triggerátlépést is jelzi. A vizsgálatok jelenetekkel és bájtonként tárolt csempetérképekkel működnek. Teszteléshez futtasd a `mingw32-make test-collision` parancsot (Linuxon `make test-collision`).
- **[M13.3 – 3D ütközés, karaktermozgás és terep](docs/roadmap/M13.3.md)** · A karakter fal mellett csúszhat, ugorhat és talajt érhet. A mozgás és a véges sugárvizsgálat ugyanazokat a térbeli dobozokat és tereposzlopokat használja. Teszteléshez futtasd a `mingw32-make test-physics3d` parancsot (Linuxon `make test-physics3d`).
- **[M13.4 – Sprite- és transzformációs animációk](docs/roadmap/M13.4.md)** · Az animáció egyszer, ismétlődve vagy oda-vissza játszható le. A kulcskockák a helyzetet, a forgást és a méretet vezérlik. Az AnimationDemo saját sprite-lapot készít, és külső fájl nélkül fut. Teszteléshez futtasd a `mingw32-make test-animation` parancsot (Linuxon `make test-animation`).
- **[M13.5 – Részecskék, varázskörök és vizuális effektek](docs/roadmap/M13.5.md)** · Egyszerre négy effekt és legfeljebb 128 részecske futhat. A SpellDemo forgó varázskört, kisülést, hullámot és elhalványuló fénycsóvákat mutat be. Teszteléshez futtasd a `mingw32-make test-effects` parancsot (Linuxon `make test-effects`).
- **[M13.6 – Determinisztikus navigáció és A*](docs/roadmap/M13.6.md)** · A kereső négy irányban járja be a TileGrid térképet, és képkockánként korlátozható a vizsgált cellák száma. Az útvonalkövető megáll, ha akadály kerül elé. Teszteléshez futtasd a `mingw32-make test-navigation` parancsot (Linuxon `make test-navigation`).
- **[M13.7 – Opcionális voxelmodul](docs/roadmap/M13.7.md)** · A szerkeszthető blokkokból a motor csak a látható lapokat építi fel. Az azonos anyagú szomszédos lapokat téglalapokká vonja össze. A világ külön mentési helyre írható.

## Korábbi változások az M11.1-től az M12.5-ig

- **[M11.1 – Grafika és ablakkezelés](docs/roadmap/M11-architecture.md)** · A képfelület, a 2D rajzolás, a szövegmegjelenítés és az ablakkezelés közös felületet kapott. A motor saját képkeverést használ.
- **[M11.2 – Megszakítható futtatás](docs/roadmap/M11.2.md)** · A virtuális gép futása szüneteltethető és folytatható. Korlátozható a futásidő, a memória és a fájlforgalom. Windowson a program külön folyamatban is futtatható időkorláttal.
- **[M11.3 – Tartós mentések](docs/roadmap/M11.3.md)** · Az alkalmazások négy mentési helyet használhatnak közös 8 MiB-os kerettel. Megszakadt írás után a futtató a legutóbbi ép példányt olvassa vissza. A [Visits.sun](docs/roadmap/Visits.sun) példa indítások között őrzi a számlálót.

- **[M11.4 – Verziózott API](docs/roadmap/M11.4.md)** · A fordító, a bájtkód-ellenőrző és a virtuális gép közös leírást használ a 69 gazdaművelethez. A `sunless --api-version` kiírja az API verzióját. A `sunless --require-api 1.0.0 verify program.slb` futtatás nélkül ellenőrzi a verzióigényt és a modult.
- **[M12.0 – Teljesítménymérés](docs/roadmap/M12.0.md)** · A `mingw32-make benchmark` (Linuxon `make benchmark`) három rögzített jeleneten méri a virtuális gép és a rajzolás idejét, valamint a folyamat memóriacsúcsát. Az [első Windows-mérés](docs/benchmarks/m12.0-windows.json) jelenetenként 600 képkockát tartalmaz.
- **[M12.1 – Állítható 3D és kezelőfelület](docs/roadmap/M12.1.md)** · A 3D felbontás, a pontfények száma, az árnyékok és az ablak nagyítása külön állítható. A 300 × 200-as belső kép mellett a kezelőfelület továbbra is 600 × 400 logikai képponton működik. A korábbi programok alapbeállításai megmaradtak.
- **[M12.2 – Textúrák és modellek gyorsítótára](docs/roadmap/M12.2.md)** · Az 1.1.0-s gazda-API új `std.console.resources` moduljával ugyanazt a textúrát vagy modellt több képkockán át használhatod. A [futtatható példa](docs/roadmap/Resources.sun) külső fájl nélkül rajzol három modellt és egy ikont. Az 1.0.0-s műveletek változatlanok.
- **[M12.3 – Indexelt modellek és kötegelt rajzolás](docs/roadmap/M12.3.md)** · Az 1.2.0-s gazda-API két új hívása az IndexedMesh és a DrawBatch. A motor kihagyja a teljesen látómezőn kívüli modelleket, miközben megőrzi az árnyékaikat. A [Batch.sun](docs/roadmap/Batch.sun) egyetlen kötegben négy példányt rajzol.
- **[M12.4 – Gyorsabb raszterizálás](docs/roadmap/M12.4.md)** · A motor gyorsabban másolja és keveri a képeket, kevesebb művelettel számolja a 3D színeket. x86-64-en az SSE2 alapból aktív útvonalát a `SUNLESS_SIMD=off` beállítással lehet letiltani. A gazda-API továbbra is 1.2.0.
- **[M12.5 – Profilok összehasonlítása és vizuális regresszió](docs/roadmap/M12.5.md)** · A `mingw32-make test-visual` hat beállítást ellenőriz képpontonként. A `mingw32-make compare-render` a teljesítményt is összeveti. Linuxon a parancs neve `make`.

Az SLB4 formátum és a Sunless Apps indító jogosultságai változatlanok. Mentéshez indítsd a programot a `--save-root` és a `--save-app` kapcsolóval.

## M11.0 · Sunless Apps

Indítsd el a `sunlessapps.exe` fájlt a kicsomagolt mappából. A **Star Catcher** játékban a Space után a nyilakkal kell öt csillagot elkapni. A **Neon Arena** ütőjét a WASD, a nyilak vagy a bal egérgombbal húzás mozgatja.

- A `sunapps/` mappában a `Benchmark_easy.sun` és a `Benchmark_heavy.sun` 20 másodperces fraktálpróbát, a `Benchmark_long.sun` több jelenetből álló tesztsort futtat.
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

A `SanctumTerrain.sun` harc nélküli, szabadon bejárható 3D völgy. Kövesd a boltozat alatt futó ösvényt a fahídig, majd mássz fel a túlparti szentélyhez. A lebegő szigeteket repülő kamerával is körbejárhatod. Alapbeállításban a jelenetet a CPU rajzolja.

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

## Ember Vale · M9.2b

Az [Ember Vale](examples/engine2d/SurvivorDemo.sun) túlélőjátékban a képességeid automatikusan elsülnek. Kezdetben csak a kardod van. Fordulj a közeledő ellenfelek felé, térj ki, majd menj közel a türkiz kristályokhoz. A felső XP-sáv megtelésekor a harc megáll, és három fejlesztés közül választhatsz.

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

Az [öt képesség és három passzív fejlesztés](docs/engine_2d.md) minden új menetben más sorrendben jelenhet meg.

## Sunless · M9.1 · Orbit 09

Az [Orbit 09](examples/engine2d/ShooterDemo.sun) felülnézetes űrlövölde. Törd át a drónok és elfogók hullámait, majd minden harmadik hullám végén küzdj meg a csatahajóval. A legjobb öt eredményt és az elért hullámot a játék megőrzi.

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

A [motorreferencia](docs/engine_2d.md) bemutatja a toplista mentését, a parallaxis számítását és a hullámkezelést.

## Sunless · M8.11b · Engine 2D és 2.5D

A [Relay 11](examples/engine2d/RaycasterDemo.sun) belső nézetű játékban két őrrobot védi az állomást. A középső teremben délre keresd az aranykulcsot. A második ajtó északkeletre van, a zöld kijárat az utolsó terem keleti falán. A két őr és a kulcs együtt 350 pontot ér.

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

A [motorreferencia](docs/engine_2d.md) bemutatja az ajtók, a látóvonal és a mélységpuffer használatát.

## Sunless · M8.10 · Engine 2D

A [Nightfall](examples/engine2d/PlatformerDemo.sun) három pályáján összesen kilenc kristályt gyűjthetsz össze. A sárga platformok magukkal visznek. Ugord át a piros őröket, és juss el a világító kapuig. A második pályán balra kell haladnod.

A **Space** indít, ugrik és a kapunál továbbléptet. Magasabb ugráshoz tartsd lenyomva. Az A/D vagy a vízszintes nyilak mozgatnak. A P szünetet tart vagy folytat. Az M a zenét és az effekteket kapcsolja. Vereség után az R az aktuális pályát indítja újra, győzelem után az elsőt. Az Esc kilép. Az F11 és az Alt+Enter teljes képernyőre vált és vissza.

A kibontott Windows-csomag gyökeréből futtasd. Az olvasási engedély az Orbit MIDI-zenéhez kell.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\PlatformerDemo.sun
~~~

A [WorldDemo](examples/engine2d/WorldDemo.sun) 1024 × 768 képpontos pályáján a WASD vagy a nyilak mozgatják a rókát. A róka a tábla mellett indul. A **Space** megmutatja az útirányokat, újabb lenyomásra vagy távolodásra a buborék eltűnik. A fák, kövek és a tábla megállítják a rókát. A folyón csak a keleti hídon lehet átkelni. Az Esc kilép. A kibontott Windows-csomag gyökeréből futtasd.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\WorldDemo.sun
~~~

Az [AudioDemo](examples/engine2d/AudioDemo.sun) az Orbit című, négysávos MIDI-zenét ismétli. A vibrafont a második ütemben elektromos zongora váltja, a kíséretet basszusgitár és a 10. csatorna dobjai adják. A motor 128 General MIDI programot és 47 ütőhangot szintetizál külső hangminták nélkül. A **bal és jobb nyíl** a zene, a **le és fel nyíl** a hangeffektek hangerejét állítja. A két sáv mutatja az aktuális szinteket. Az **A** a WAV-mintát, az **S** az Ogg Vorbis-mintát, a **D** a szintetizált hangot indítja. A Space újra lejátssza az akkordot, az Esc kilép. A kibontott csomag gyökeréből futtasd.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\AudioDemo.sun
~~~

Az [Arena](examples/engine2d/Arena.sun) játékban a lefelé tartó labdát az ütő felső élével kell visszaütni. Minden találat egy pontot ér. Tartsd lenyomva a bal egérgombot az ütő irányításához, vagy használd a nyilakat és a WASD-t. A jobb gomb és a Space gyorsít, az **R** új kört indít, az Esc kilép. Az ütőtalálat, a falról pattanás és a labdavesztés külön hangot kap. A [motor referenciája](docs/engine_2d.md) bemutatja az időzítést és a billentyűkódokat.

~~~powershell
.\sunless.exe --steps 0 --allow console.write run examples\engine2d\Arena.sun
~~~

A [SpriteDemo](examples/engine2d/SpriteDemo.sun) az SLAS-fájlból betöltött űrhajót és az élő állapotfeliratot ugyanarra a háttérpufferre rajzolja. A WASD mozgat, a Space gyorsít, az Esc kilép. A projekt vagy a kibontott Windows-csomag gyökeréből futtasd.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\SpriteDemo.sun
~~~


A **sunless.exe** önmagában lefordítja és futtatja a Sunless-forrásokat. A fordító a programba ágyazott SLB4 modul. A használathoz sem Python, sem külön driverfájl nem kell. Az alábbi PowerShell-parancsok a projekt vagy a kibontott Windows-csomag gyökeréből futtathatók.

~~~powershell
.\sunless.exe --allow console.write run demos\gdi\Pulse.sun
.\sunless.exe --allow console.write run examples\hello\src\App.sun
.\sunless.exe build examples\hello\src\App.sun -o hello.slb
.\sunless.exe verify hello.slb
.\sunless.exe --allow console.write exec hello.slb Main
~~~

A Pulse egy villogó arcot rajzol. A hello példa kiírja a `Sunless Engine` szöveget. A Main I32 eredménye a folyamat kilépési kódja. A `Result<Unit,IoError>` eredménynél az Ok kódja 0, az Err kódja 1. Az `exec` az eredményt is megjeleníti. A `build` a `-o` elhagyásakor a forrás mellett, .slb kiterjesztéssel ment. Meglévő fájlt nem ír felül. A korábbi buildből megmaradt hello.slb esetén válassz másik kimeneti nevet.

MSYS2 UCRT64 alatt telepítsd a `mingw-w64-ucrt-x86_64-libvorbis` csomagot is. A fordító statikusan linkeli a libvorbisfile, libvorbis és libogg könyvtárakat. A `mingw32-make windows` MinGW-w64 alatt felépíti a GDI-képes CLI-t és a grafikus sunless-vm.exe futtatót. A [Windows-útmutató](docs/human/windows.md) részletezi a jogosultságokat, a korlátokat és az önfordítás ellenőrzését.

## Sunless 0.7.0 · M6 lezárva

A [Sunless fordító](compiler_sun/Driver.sun) a saját forrásából bájtra azonos SLB4 modult épít. A kiadott [driver](compiler_sun/driver.slb) és az önálló VM segítségével a C induló fordító nélkül fordíthatsz. A [háromlépcsős próba és a mérési eredmények](docs/M6.4b.md) a fixpontot és a példaprogramok egyezését is dokumentálják.

~~~sh
make
make selfhost
work=$(mktemp -d)
python3 tools/sunlessc.py examples/hello/src/App.sun "$work/hello.slb"
./sunless-vm --allow console.write exec "$work/hello.slb" Main
~~~

A `make` az önálló VM-et építi. A teljes bootstrap-próbát a `make bootstrap` indítja. A korábbi példákban használt `./sunless` parancsot a `make reference` építi újra a C forrásból. Ez a projektleírókhoz, a korábbi célprofilokhoz és a referencia-összehasonlításhoz továbbra is rendelkezésre áll.

## Előzmény · M6.4a · SLB4 generátor

A [Sunless fordító](compiler_sun/Driver.sun) a forrás ellenőrzése után SLB4 fájlt ír. A [használati útmutató](docs/M6.4a.md) bemutatja a mellékelt driver futtatását és a C emitterrel végzett összevetést. Az M6.4a kiadásban még a 0.6.3-as C referencia volt az alapértelmezett CLI.

## M6.3 · Szemantikai ellenőrző

A [Sunless ellenőrző](compiler_sun/Check.sun) az AST-n feloldja a neveket, ellenőrzi a típusokat, a tulajdonlást, a kölcsönzéseket és a hívók hatásait. Önállóan futtatható SLB4 modulként is elérhető.

~~~sh
make
./sunless verify compiler_sun/checker.slb
./sunless --steps 500000000 --allow-read examples exec compiler_sun/checker.slb Check m3.sun
python3 tests/m6_check.py
~~~

A Checked eredmény tartalmazza a típustáblát és az AST-t. A Failed az első hibakódot és bájttartományt adja. Importokat tartalmazó programhoz a [csomagolási útmutató](docs/human/semantic.md) lépéseit kövesd. A normál fordításban a C referencia működik.

[Mérési eredmények](docs/M6.3.md) · [Gépi jegyzőkönyv](docs/agent/checker.json) · [Állapot](PROJECT_STATUS.md) · [M6 terv](docs/M6.md)

## M6.2 · Parser és AST

A [Sunless parser](compiler_sun/Parser.sun) a lexer kimenetéből [indexelt szintaxisfát](compiler_sun/Ast.sun) állít elő. A [modulfeloldó](compiler_sun/Graph.sun) az együttesen átadott forrásokat kapcsolja össze. A mellékelt SLB4 modul közvetlenül futtatható.

~~~sh
make
./sunless verify compiler_sun/parser.slb
./sunless --steps 500000000 --allow-read examples/engine/src exec compiler_sun/parser.slb Parse App.sun false
python3 tests/m6_parser.py
~~~

A Parse egy fájlt olvas, a Bundle több modul összefűzött forrását fogadja. A normál fordításban a C referencia maradt aktív. [Használat és korlátok](docs/human/parser.md) · [Mérés](docs/M6.2.md) · [Gépi jegyzőkönyv](docs/agent/parser.json) · [M6 terv](docs/M6.md)

## M6.1 · Sunless lexer

Az első Sunless nyelvű fordítófázis a [Lexer.sun](compiler_sun/Lexer.sun). A [Driver.sun](compiler_sun/Driver.sun) végzi a fájlolvasást. A következő parancs a lexer saját forrását tokenizálja a 2. fejezet szerint.

~~~sh
make
./sunless --steps 500000000 --allow-read compiler_sun run compiler_sun/Driver.sun Lex Lexer.sun true
python3 tests/m6_lexer.py
~~~

A Lex utolsó argumentuma false esetén a 0.6.0 C lexer pontos viselkedését kéri. A teljes fordításban továbbra is a C referencia működik. [Profilok és kimenet](docs/human/lexer.md) · [Gépi jegyzőkönyv](docs/agent/lexer.json) · [M6 terv](docs/M6.md) · [Projektállapot](PROJECT_STATUS.md)

## M6.0 · A saját fordító alapjai

Az M5 a 0.5.8 kiadással lezárult. Az [M6 terv](docs/M6.md) négy ellenőrizhető lépcsőben vezeti át a fordítást Sunless nyelvre. A jelen kiadásban a C17 induló fordító és a VM már támogatja a List<T> típust és a külön engedélyezett std.fs.WriteAll műveletet.

~~~sh
make
./sunless run examples/bootstrap/Tokens.sun ScanProbe 10000 9999
mkdir -p .tmp
out=$(mktemp -d .tmp/output.XXXXXX)
./sunless --allow-write "$out" run examples/bootstrap/Output.sun SavePair pair.bin 0 255
~~~

A rekordpróba 9999-es pozíciót ad vissza. A második program az új fájlba a 00 ff bájtokat írja. A meglévő fájlok védettek. [Használat és korlátok](docs/human/bootstrap.md) · [Biztonság](SECURITY.md) · [Projektállapot](PROJECT_STATUS.md)

## M5.8 · Képkockánkénti léptetés

A [Rolling.Step](docs/human/step.md) egyetlen új bemenettel frissíti a hat elérhető képkockát. A Rolling.Push továbbra is három lépést ad hozzá. Az egyedi és csoportos hívások ugyanazon az ablakon váltogathatók.

~~~sh
make
./sunless run examples/engine/src/App.sun StepFrames 1 7 false 0 0
./sunless run examples/engine/src/App.sun StepFrames 2 8 true 1 1
python3 tools/regress.py examples/engine/step.json examples/engine/src/App.sun --report-version 3
~~~

Az első próba után a 2–7. lépés érhető el, a hetedik x értéke 28,5. A második próba a nyolcadik képkocka szünetét mozgásra cseréli. Az utolsó x értéke 37,5. [Költségek és eredmények](docs/human/step-results.md) · [Projektállapot](PROJECT_STATUS.md)

## M5.7 · Gördülő előzménytár

A [Rolling modul](docs/human/rolling.md) három lépésenként frissíti a hat elérhető képkockát. A megtartott lépések eredeti sorszámukkal kérhetők vissza és módosíthatók.

~~~sh
make
./sunless run examples/engine/src/App.sun RollingFrames 1 4 false 0 0
./sunless run examples/engine/src/App.sun RollingFrames 2 7 true 0 1
python3 tools/regress.py examples/engine/rolling.json examples/engine/src/App.sun --report-version 3
~~~

Az első próba a 4–9. lépésből a negyediket adja vissza, ahol x = 20. A második a 7. lépést szünetre cseréli. Az utolsó x értéke így 37,5. [Mérések](docs/human/rolling-results.md) · [Projektállapot](PROJECT_STATUS.md)

## M5.6 · Összekapcsolt felvételek

A [Replay modul](docs/human/chain.md) két háromlépéses felvételből hat képkockás történetet készít. A Revise egy kiválasztott bemenetet cserél ki, és a következményeit a második felvétel végéig újraszámolja.

~~~sh
make
./sunless run examples/engine/src/App.sun ChainFrames 2 2 0.5  1 0.5 0 1 1 0.5  1 0.5 0 1 2 0.5
python3 tools/regress.py examples/engine/chain.json examples/engine/src/App.sun --report-version 3
~~~

A második képkockában mozgás váltja fel a szünetet. Az új x értékek 13 → 16 → 20 → 24,5 → 24,5 → 29. A firstDifference értéke 2, a code és a mismatch egyaránt 0. [Eredmények](docs/human/chain-results.md) · [Projektállapot](PROJECT_STATUS.md)

## M5.5 · Állapot-visszaállítás és újraszimuláció

A [Replay.Rollback](docs/human/rollback.md) kiválasztja a mentett jelenetet, megőrzi az addigi lépéseket, és a hátralévő képkockákat új bemenetekkel számolja ki. Külön ellenőrzi az új ágat az induló állapottól.

~~~sh
make
./sunless run examples/engine/src/App.sun RollbackFrames 1  1 0.5 0 1 1 0.5  4 1 2 0.5 1 0.5
python3 tools/regress.py examples/engine/rollback.json examples/engine/src/App.sun --report-version 3
~~~

A szünet helyére mozgás kerül. Az új x értékek 13 → 16 → 20. A firstDifference értéke 2, a code és a mismatch egyaránt 0. [Eredmények](docs/human/rollback-results.md) · [Projektállapot](PROJECT_STATUS.md)

## M5.4 · Determinisztikus visszajátszás

A [Replay modul](docs/human/replay.md) három egymást követő képkockát rögzít és újra lejátszik. A köztes állapotok és az ütemezési tervek alapján megadja az első eltérés helyét.

~~~sh
make
./sunless run examples/engine/src/App.sun ReplayFrames 1 0.5 0 1 1 0.5
./sunless run examples/engine/src/App.sun CompareReplay 0 1 0 2 1 1 0 2 0 1 1 1
python3 tools/regress.py examples/engine/replay.json examples/engine/src/App.sun --report-version 3
~~~

Az első próbában a firstDifference értéke 0, az x koordináta 13 → 13 → 16,5. A második próba 1-et ad, mert a két szünet felcserélése csak az első képkocka eredményét változtatja meg. [A 12 próba eredményei](docs/human/replay-results.md) · [Projektállapot](PROJECT_STATUS.md)

## M5.3 · Egyszálú rendszerütemező

A [Scheduler](docs/human/scheduler.md) sorrendbe rendezi a három feladatot. A körkörös függőséget és a rendezetlen írási ütközést még az órafrissítés előtt jelzi. A RunFrame az állapotot is megmutatja.

~~~sh
make
./sunless run examples/engine/src/App.sun PlanFrame 1 2 3 -1 1 0
./sunless run examples/engine/src/App.sun RunFrame 1 2 3 -1 1 0 false 0.5
python3 tools/regress.py examples/engine/scheduler.json examples/engine/src/App.sun --report-version 3
~~~

A várt sorrend 2 → 1 → 3, a pozíció (13, 1). A [13 próba](docs/human/scheduler-results.md) között hibás tervek és visszagörgetés is szerepelnek. A [projekt állapota](PROJECT_STATUS.md) tartalmazza a korlátokat és a következő javasolt lépést.

## M5.2 · Önálló komponensek

A [Components modul](docs/human/components.md) külön kezeli a pozíciót és sebességet. A [mérési eredmények](docs/human/components-results.md) megmutatják, mely entitásoknál futott le a mozgásszámítás. Az Entity.Slot felsorolás új Bare ágát a korábbi teljes match kifejezésekben is kezelni kell.

~~~sh
make
./sunless run examples/engine/src/App.sun Filter true true false 0.5
./sunless run examples/engine/src/App.sun Reuse
python3 tools/regress.py examples/engine/components.json examples/engine/src/App.sun --report-version 3
~~~

## M5.1 · Entitások életciklusa

Az [Entity modul](docs/human/entities.md) két helyen tárol testeket. A törölt entitás helyét új generációval lehet lefoglalni. Az [újrafelhasználási próba](docs/human/entities-results.md) ugyanazt a helyet ezer alkalommal törli és újra kiosztja.

~~~sh
make
./sunless run examples/engine/src/App.sun Lifecycle false 0.5
./sunless run examples/engine/src/App.sun Recycle 1000
python3 tools/regress.py examples/engine/entities.json examples/engine/src/App.sun --report-version 3
~~~

## M5.0 · Grafika nélküli világfrissítés

Az [M4 lezárása](docs/M4-close.md) után az első [Sunless Engine példa](docs/human/engine.md) két testet és két órát frissít. A szünet alatt csak a felületi idő telik. A program a hibás képkockát teljes egészében elveti.

~~~sh
make
./sunless run examples/engine/src/App.sun Resume
python3 tools/regress.py examples/engine/suite.json examples/engine/src/App.sun --report-version 3
~~~

A [mért eredmények](docs/human/engine-results.md) külön mutatják az egy képkockára jutó mozgás- és órafrissítések számát.

## M4.23 · Ellenőrzött forrástérkép

Az M4 zárókiadásában a [build-map és a locate.py](docs/human/source-map.md) a VM hívási láncát a forrásfájlhoz köti. A kódrészletek külön kérhetők, és csak ellenőrzött forrásból jelennek meg. A normál build és az SLB formátum változatlan.

## Strukturált hívási lánc

Az M4.22 [VM-profilja és regressziós jelentése](docs/human/trace.md) megmutatja a megszakítás helyét és az aktív hívókat. A [mellékelt példában](docs/human/trace-example.md) az első program szándékosan nullával oszt, a második kezeli az üres bemenetet.

~~~sh
make
python3 tools/regress.py examples/trace/suite.json examples/trace/Ratio.sun --report-version 3
python3 tools/regress.py examples/trace/suite.json examples/trace/Guard.sun --report-version 3
~~~

## Kimeneti hibadiagnosztika

Az M4.21 [regressziós jelentése](docs/human/diagnostics.md) megmutatja az első eltérés helyét a kimenetben. A [szándékosan hibás példa](docs/human/diagnostic-example.md) 1-es kilépési kóddal zárul. A --show-diff kapcsoló engedélyezi a rövid szövegrészleteket.

~~~sh
make
python3 tools/regress.py examples/diagnostics/suite.json examples/diagnostics/Typo.sun --baseline examples/diagnostics/Reference.sun --console --show-diff
~~~

## Több bemenetes regresszióvizsgálat

Az M4.20 [tesztfuttatója](docs/human/regress.md) minden bemenethez ellenőrzi a várt kimenetet és a megadott költségkorlátokat. A [mért példák](docs/human/regress-results.md) számtani és textúraolvasási eseteket tartalmaznak.

~~~sh
make
python3 tools/regress.py examples/compare/suite.json examples/compare/after.sun --baseline examples/compare/before.sun
~~~

## Programváltozatok összehasonlítása

Az M4.19 [összehasonlítója](docs/human/compare.md) azonos bemenettel futtat két Sunless-verziót, és az eredmény ellenőrzése után eljárásonként jelzi a változásokat. A [mért példák](docs/human/compare-results.md) a hívásszám csökkenését és az eltérő irányban változó költségeket mutatják.

~~~sh
make
python3 tools/compare.py examples/compare/before.sun examples/compare/after.sun Score 7
~~~

## VM-profilozás

Az M4.18 [profilozója](docs/human/profile.md) összesítve és eljárásonként mutatja a bájtkód végrehajtási költségét. A [kilenc mintafutás](docs/human/profile-rows.md) bemutatja, mikor jár együtt a kevesebb utasítás több beolvasott adattal.

~~~sh
SUNLESS_PROFILE=json ./sunless --allow-read examples/resource/data run examples/resource/src/App.sun SampleBalanced grid.slas 1 2 0 2
~~~

## Költségalapú RGBA8 mintavétel

Az M4.17 [SampleBalanced eljárása](docs/human/balanced.md) kis hézagokat is áthidal, ha így kevesebb olvasás kell. A három színhez legfeljebb 64 bájt pixeladatot kér. A [mérési napló](docs/human/batch.md) hét eseten mutatja be a három stratégiát.

Az M4.16 SampleAdaptive eljárása egy megnyitással csak a három kért színhez szükséges pixeleket olvassa be. Az azonos és a szomszédos oszlopokat összevonja. Az eredmény a hívás sorrendjét követi.

Az M4.15 [Rows modulja](examples/resource/src/Rows.sun) teljes sort, soron belüli szakaszt vagy három kiválasztott színt ad vissza. A [használati útmutató](docs/human/rows.md) leírja a korlátokat és a mérést. Linux x86-64 rendszeren openat2 támogatással a Sunless könyvtárból futtatható a példa.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read data exec "$file" ReadRow grid.slas 0
  "$SL" --allow-read data exec "$file" ReadSpan grid.slas 1 1 2
  "$SL" --allow-read data exec "$file" SampleRow grid.slas 1 2 0 1
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" SampleAdaptive grid.slas 1 2 0 2
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" SampleBalanced grid.slas 1 2 0 2
)
~~~

## Részleges textúraolvasás

Az M4.14 [Partial modulja](examples/resource/src/Partial.sun) ugyanazon megnyitott fájlból olvassa ki a fejlécet és a kért pixelt. A [ResourceDemo](examples/resource/src/App.sun) három új belépési pontja Linux x86-64 rendszeren openat2 támogatással a kicsomagolt Sunless könyvtárból próbálható ki.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read data exec "$file" FileSize grid.slas
  "$SL" --allow-read data exec "$file" TextureInfo grid.slas
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" SamplePartial grid.slas 1 1
)
~~~

A fájl 52 bájtos, az azonosító 42, a méret 3 × 2. A kiválasztott pixel RGBA értéke (16, 32, 48, 64). A mintavétel 28 fejlécbájtot és 4 pixelbájtot olvas. A [használati útmutató](docs/human/partial.md), a [gépi interfész](docs/agent/partial.json) és a [mérési napló](docs/bench-partial.json) tartalmazza a korlátokat és a megismételhető mérést.

## Tartományos fájlolvasás

Az M4.13 új std.fs.ReadRange művelete egy fájl kiválasztott bájtjait olvassa be. Az [AssetProbe](examples/assets/src/App.sun) Range és RangeSize eljárásaival kipróbálható. Linux x86-64 rendszeren openat2 támogatással futtasd a parancsokat a kicsomagolt Sunless könyvtárban.

~~~sh
SL="$PWD/sunless"
(
  cd examples/assets
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read ../resource/data exec "$file" Range grid.slas 16 12
  "$SL" --allow-read ../resource/data exec "$file" Range grid.slas 44 4
)
~~~

Az első hívás az RGBA fejlécet olvassa ki, a második az (1, 1) pixel négy bájtját adja vissza 10203040 hexadecimális alakban. Az eltolásokat az ismert mintához választottuk. A [használati útmutató](docs/human/ranges.md), a [gépi interfész](docs/agent/ranges.json) és a [mérési napló](docs/bench-range.json) részletezi a határokat. A teljes tesztsorhoz ritka fájlokat támogató ideiglenes könyvtár szükséges.

## Közvetlen fájlolvasás

Az M4.12 futtató a std.fs.ReadAll változatlan Sunless felületén keresztül közvetlenül a Bytes objektumba olvas. Linux x86-64 rendszeren openat2 támogatással a kicsomagolt Sunless könyvtárból próbálható ki.

~~~sh
SUNLESS_PROFILE=1 SUNLESS_AUDIT=1 ./sunless --allow-read examples/assets/data run examples/assets/src/Assets.sun Size sample.bin
~~~

Az eredmény Ok 8. A direct_bytes értéke 8, a probe_bytes és a file_resizes értéke 0. A [működési leírás](docs/human/direct-read.md), a [gépi interfész](docs/agent/files.json) és a [mérési napló](docs/bench-read.json) a csomag része. A make test és make sanitize a hibaszimulációhoz GNU ld --wrap támogatást igényel.

## ByteView

A std.view modul olvasható bájttartományokat kínál. A [Sample](examples/resource/src/App.sun) az SLAS fájlban lévő pixelhez két nézetet használ. A SampleOwned ugyanazt a színt a saját tulajdonú textúrából olvassa ki. Linux x86-64 rendszeren openat2 támogatással futtasd a parancsokat a kicsomagolt Sunless könyvtárban.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" Sample grid.slas 1 1
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" SampleOwned grid.slas 1 1
)
~~~

A szín mindkét esetben (16, 32, 48, 64). A slice_bytes számláló a mintán 0, illetve 60. A [használati útmutató](docs/human/views.md), a [gépi interfész](docs/agent/views.json) és a [mérési napló](docs/bench-views.json) bemutatja az élettartamot és a teljesítményt. Új méréshez futtasd a python3 tools/bench_views.py parancsot.

## RGBA8 textúrák

A [Texture modul](examples/resource/src/Texture.sun) nyers RGBA8 textúrákat tölt be az SLAS v1 fájlokból. A [ResourceDemo](examples/resource/src/App.sun) két új művelete a teljes textúrát vagy egy kiválasztott pixel színét adja vissza. A kicsomagolt Sunless könyvtárban Linux x86-64 rendszeren futtasd a parancsokat.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read data exec "$file" LoadTexture grid.slas
  "$SL" --allow-read data exec "$file" Sample grid.slas 1 1
)
~~~

A 3 × 2 pixeles minta (1, 1) pontjában az RGBA érték (16, 32, 48, 64). A [használati útmutató](docs/human/texture.md), a [gépi interfész](docs/agent/texture.json) és a [formátumleírás](spec/formats/rgba8-v1.json) tartalmazza a részleteket.

## Típusos erőforrás-betöltés

Az [Asset.Load](examples/resource/src/Asset.sun) egy SLAS fájlt olvas be, majd a fejléc ellenőrzése után átadja az azonosítót, a típuskódot és az adatbájtokat. A [ResourceDemo](examples/resource/src/App.sun) két közvetlenül indítható műveletet kínál. A kicsomagolt Sunless könyvtárban futtasd a parancsokat Linux x86-64 rendszeren.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read data exec "$file" Load sample.slas
  "$SL" --allow-read data exec "$file" ReadPayload sample.slas
  "$SL" --allow-read data exec "$file" Load missing.slas
)
~~~

A Load a mintafájlnál Ready állapotot ad, a ReadPayload a fejléc nélküli 534c00ff80000a01 bájtsorozatot tartalmazó Ready értéket adja. A hiányzó fájl Failed eredményt ad 2-es Linux hibakóddal. A [használati útmutató](docs/human/loading.md) és a [gépi szerződés](docs/agent/loading.json) a hibakódokat és a szükséges engedélyeket is ismerteti.

## Generikus variánsok

A [StateDemo](examples/variants/src/App.sun) három állapottal szimulálja egy textúra betöltését. A [Loading modul](examples/variants/src/Loading.sun) a State típust és a ValueOr műveletet definiálja. A projekt gyökeréből a mellékelt Linux x86-64 futtatóval vagy a make után próbálható ki.

~~~sh
SL="$PWD/sunless"
(
  cd examples/variants
  "$SL" check
  "$SL" run
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" exec "$file" Texture 0
  "$SL" exec "$file" Texture 1
  "$SL" exec "$file" Texture 404
  "$SL" exec "$file" Width 1
)
~~~

A három Texture hívás sorrendben Pending, Ready és Failed állapotot ad. A Width eredménye 1024. A [használati útmutató](docs/human/variants.md), a [gépi minta](docs/agent/variants.json) és a [nyelvtan](spec/grammar/m4-variants.ebnf) részletezi a szabályokat.

## Generikus rekordok

A [RecordDemo](examples/records/src/App.sun) ugyanazzal a Vector3 sablonnal számolja ki a rácspontok és a lebegőpontos pozíciók összegét. A Pair két végpontot vagy két szöveget tárol. A projekt gyökeréből a mellékelt Linux x86-64 futtatóval vagy a make után próbálható ki.

~~~sh
SL="$PWD/sunless"
(
  cd examples/records
  "$SL" check
  "$SL" run
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" exec "$file" Translate 1.5,2,-1 2.5,-4,0.5
  "$SL" exec "$file" Endpoints 1,2,3 4,5,6
  "$SL" exec "$file" Labels nap hold
)
~~~

A Translate eredménye {"x":4,"y":-2,"z":-0.5}. A [rekordok útmutatója](docs/human/records.md), a [gépi leírás](docs/agent/records.json) és a [nyelvtan](spec/grammar/m4-records.ebnf) tartalmazza a részleteket.

## Generikus műveletek

Az [Utility modul](examples/generic/src/Utility.sun) műveleteit az [App](examples/generic/src/App.sun) egész és lebegőpontos számokkal, valamint Point rekorddal használja. Az I32 típusú kétszerezés három hívásához egyetlen példány készül.

~~~sh
SL="$PWD/sunless"
(
  cd examples/generic
  "$SL" check
  "$SL" describe src/App.sun Utility.Twice
  "$SL" run
  file=$("$SL" build)
  "$SL" exec "$file" Score 7
  "$SL" exec "$file" Move 1,2 8,9 true
)
~~~

A Score eredménye 42, a Move a (8, 9) pontot adja vissza. A [használati útmutató](docs/human/generics.md), a [gépi interfész](docs/agent/generics.json) és a [nyelvtan](spec/grammar/m4-generics.ebnf) részletezi a támogatott műveleteket.

## Bináris adatok értelmezése

Az új [Resource.sun](examples/resource/src/Resource.sun) példa saját Sunless-kódban dolgozza fel a 16 bájtos SLAS fejlécet, majd külön Bytes értékként adja vissza a tartalmat.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  "$SL" --allow-read data run src/Resource.sun Inspect sample.slas
  "$SL" --allow-read data --allow console.write run
)
~~~

A mintában az azonosító 16909060, a típuskód 1, a nyers adat 534c00ff80000a01. A második parancs sikeres kimenete SLAS accepted. A [használati útmutató](docs/human/bytes.md), az [AI-interfész](docs/agent/bytes.json) és a [kísérleti fájlformátum](spec/formats/slas-v1.json) a csomag része.

## Bináris erőforrások

Az AssetProbe nyolcbájtos mintafájlt olvas. Linux x86-64 rendszeren openat2 támogatás szükséges az olvasáshoz, a fordításhoz pedig a linux/openat2.h fejléc.

~~~sh
SL="$PWD/sunless"
(
  cd examples/assets
  "$SL" --allow-read data --allow console.write run
  "$SL" --allow-read data run src/Assets.sun Load sample.bin 8
)
~~~

A várt első sor Asset size OK. A második eredmény hex mezője 534c00ff80000a01. A [fájlkezelési útmutató](docs/human/files.md), a [gépi interfész](docs/agent/files.json) és az [SLB4 leírása](spec/bytecode/slb4.md) tartalmazza a korlátokat.

## Konzol, szöveg és hatások

~~~sh
SL="$PWD/sunless"
(
  cd examples/hello
  "$SL" check
  "$SL" --allow console.write run
)
~~~

A példa kiírja a Sunless Engine sort. Engedély nélkül az indítás SL-F002 hibával megáll. A [használati útmutató](docs/human/effects.md), az [AI-interfész](docs/agent/effects.json) és az [SLB3 leírása](spec/bytecode/slb3.md) tartalmazza az új szerződéseket.

## Helyi projektek

A [projektútmutató](docs/human/project.md) és a [gépi leírás](docs/agent/project.json) bemutatja az alkalmazásokat, a könyvtárakat és az AI számára lekérdezhető projektgráfot. A mellékelt MotionDemo öt modulból áll. A futás akkor sikeres, ha a fizikai lépés mindhárom koordinátája helyes.

~~~sh
SL="$PWD/sunless"
(
  cd examples/project
  "$SL" check
  "$SL" project --json
  "$SL" build
  "$SL" run
  echo "$?"
)
~~~

A várt kilépési kód 0. Új alkalmazáshoz használd a `./sunless init Demo`, könyvtárhoz a `./sunless init Math --lib` parancsot.

## Többfájlos programok

A négyfájlos [Game példa](examples/project/Game.sun) külön modulba szervezi a típusokat, a matematikát és a fizikai rendszert. A teljes projekt egyetlen bájtkódfájlba fordul.

~~~sh
./sunless check4 examples/project/Game.sun
./sunless graph examples/project/Game.sun
./sunless exec examples/project/Game.slb Step 0.5 10,20,30 4,-2,6
~~~

Elvárt pozíció (12, 19, 33). A [modulútmutató](docs/human/modules.md) a fordítási lépéseket és a hibakódokat, az [AI-leírás](docs/agent/modules.json) a gépi interfészt tartalmazza.

## Mentett programok

Az SLB2 fájl önállóan hordozza a veremutasításokat, az összetett típusokat, a konstansokat és a mintaválasztás adatait. A futtatáshoz a Sunless virtuális gép kell, az eredeti .sun fájl és a fordítási könyvtár elhagyható. Az SLB1 modulokat ugyanaz a parancs kezeli.

## Azonnali próba Linux x86-64 rendszeren

~~~sh
./sunless --version
./sunless verify examples/m3.slb
./sunless exec examples/m3.slb Integrate 0.5 4,-2,6 10,20,30
./sunless exec examples/m3.slb Checked false
./sunless exec examples/m2.slb Factorial 5
~~~

Az elvárt eredmények sorrendben a 0.6.1 verzió, OK SLB2, a (12, 19, 33) pozíció, az Err ág „hiányzó adat” szöveggel, majd 120. Új modul fordításához használható a következő két parancs.

~~~sh
./sunless build examples/m3.sun sajat.slb
./sunless exec sajat.slb Default true
~~~

A build szándékosan nem ír felül meglévő fájlt. A [formátum leírása](spec/bytecode/slb2.md), a [munkaterv](docs/SLB2-plan.md) és a [tesztnapló](docs/test-results.txt) a csomag része.

## M3 forrásprofil

A saját Sunless fordító és virtuális gép új forrásprofilja rekordokat, címkézett uniókat, lebegőpontos számokat, Text értékeket, tulajdonátadást és hibaterjesztést támogat. A csomag C17 forrást, Linux x86-64 binárist, példákat és teszteket tartalmaz.

## 3D próba

~~~sh
./sunless --version
./sunless check3 examples/m3.sun
./sunless run examples/m3.sun Integrate 0.5 4,-2,6 10,20,30
./sunless run examples/m3.sun Checked false
~~~

Az új pozíció (12, 19, 33). A második példa az Err ágban visszaadja a „hiányzó adat” üzenetet. A közvetlen futtatás és a mentett modul ugyanazt a veremgépet használja.

- [M3 használati útmutató](docs/human/m3.md)
- [Gépi szerződés](docs/agent/m3.json)
- [Munkaterv](docs/M3.md)
- [Eredmények és ismert korlátok](PROJECT_STATUS.md)

## M2 kompatibilitási profil

A C17-ben írt Linux-fordító az M2 nyelvi részhalmazt saját SLB1 bájtkódra fordítja. A Sunless virtuális gép közvetlenül vagy mentett modulból futtat. A teljes nyelvi terv további szolgáltatásai fokozatosan készülnek.

## Első futtatás

~~~sh
./sunless run examples/motion.sun Advance 10 4 2
./sunless check2 examples/m2.sun
./sunless exec examples/m2.slb Factorial 5
~~~

Az első eredmény 18, a harmadik 120. Az examples/m2.slb az examples/m2.sun mellékelt fordítása. A [futtatási útmutató](docs/human/run.md) ismerteti a lépéseket, hibákat, memória- és végrehajtási korlátokat. A [bájtkód leírása](spec/bytecode/format.md) és a [gépi szerződés](docs/agent/run.json) külön olvasható.

## Gyors próba Linux x86-64 rendszeren

A mellékelt bináris a tesztelt Debian-környezethez készült. Más rendszeren érdemes forrásból újraépíteni. A bináris futásához glibc és libcrypto.so.3 szükséges. Fordításhoz C17, make és OpenSSL fejlécek kellenek. A teszt és a szerkesztési segéd Python 3.9 vagy újabb verziót és jsonschema 4.18+ csomagot igényel. Debianon a csomagok neve build-essential, libssl-dev, python3 és python3-jsonschema.

~~~sh
make clean
make
./sunless --version
./sunless check examples/motion.sun
./sunless check --ast examples/motion.sun
make test
~~~

A szöveges ellenőrzés várt kimenete „OK  M1  2 op”. A következő parancs szándékosan 1 állapottal tér vissza. A második argumentum Bool, az Advance művelet I32 értéket vár.

~~~sh
./sunless check --json tests/negative/argument.sun
~~~

Az examples/motion.sun fájlban a javított változat található. A célzott szerkesztéshez külön kimeneti fájlt használj.

~~~sh
python3 tools/edit.py examples/motion.sun examples/edit.json > preview.sun
./sunless check preview.sun
~~~

## Tájékozódás

- [Aktuális állapot és korlátok](PROJECT_STATUS.md)
- [Nyelvi specifikáció](spec/language.md) és [M1 nyelvtan](spec/grammar/m1.ebnf)
- [Ellenőrzési útmutató](docs/human/check.md) és [gépi szerződés](docs/agent/check.json)
- [Munkaterv](docs/M1.md), [döntések](docs/decisions/0001.md), [tesztnapló](docs/test-results.txt)
- [Közreműködés](CONTRIBUTING.md) és [licenc](LICENSE)
