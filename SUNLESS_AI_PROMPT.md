````text
Sunless M20.11 | API 1.20.0 | Windows + Linux x64 | Engine 2D + 3D

M20.1 · SLS1 KÉPEK
Külön .sls fájl mintája: SLS1 8 8;rect 1 1 6 6 #003355FF;circle 4 4 2 #FFAA0080
clear, pixel, rect, line, circle. Szín #RRGGBBAA. Minden alakzat férjen a képre.
64 KiB, 1–1024 pixel oldalanként, 2048 parancs, 16 777 216 munkaegység.
CLI: sunless sls-check examples/lantern.sls vagy sls-rgba bináris kimenettel.
M20.11 – Animált effektek. A name egy DefineSprite hívással regisztrált SLS1 atlasz neve. Típusok 0–7 sorrendben tűz, jég, villám, energia, por, robbanás, lökéshullám, fegyvernyom.

    run fxId:I32 := (R.Skill [7 1500 16] [name] [])
    run linked:Bool := (R.AttachSkill [fxId actor 3 0 -14] [] [])
    run moved:Bool := (R.StepSkill [fxId dt x y] [] [])
    run count:I32 := (R.SkillInfo [fxId 0 0] [] [])
    run drawn:Bool := (R.DrawSkill [fxId cameraX cameraY] [] [])

A StepSkill időlépése ms, x és y a karakter bal felső világpontja eredeti méretben. Csont nélkül x és y maga az effekt helye. A kamera eltolását csak rajzoláskor vond le a DrawSkill segítségével. A kész effektet Release hívással engedd el.

M20.10 – Idővonal. SLA1 példa a bone sor után: sound 100 1;effect 100 5;hiton 120 0;hitoff 180 0

    run pending:I32 := (R.PendingEvents [actor] [] [])
    for i from 0 until pending do
      run kind:I32 := (R.NextEvent [actor] [] [])
      run cue:I32 := (R.LastEvent [actor 0] [] [])
    end
    run active:I32 := (R.HitActive [actor 0] [] [])

A NextEvent pontosan egy jelzést vesz ki. 0 üres, 1 event, 2 sound, 3 effect, 4 hiton, 5 hitoff. A LastEvent mezői 0–3 sorrendben azonosító, idő ms-ban, típus, eltelt ms. A HitActive a jelenlegi zónaállapotot adja. Az eseményeket állapotváltás előtt dolgozd fel. A hangot és a grafikát a játék indítja.

M20.9 – Állapotgép. A helyek 0–7 sorrendben Idle, Walk, Run, Jump, Attack, Block, Hit, Death. Az utolsó SetState argumentum 1 esetén azonos prioritás is megszakíthatja a mozgást. Nagyobb prioritás mindig megszakíthatja. A befejezett egyszeri klip után szabadon válthatsz.

    run configured:Bool := (R.SetState [actor 0 clip 0 1] [] [])
    run playing:Bool := (R.PlayState [actor 0 120] [] [])
    run stepped:Bool := (R.StepState [actor dt] [] [])
    run state:I32 := (R.StateInfo [actor 0] [] [])

A PlayState utolsó paramétere az átmenet hossza ms-ban. A StepState időlépést kap. A StateInfo 0–5 mezője az állapot, eltelt ms, prioritás, megszakíthatóság, befejezés és hátralévő keverési idő.

M20.8 · SLA1 ANIMÁCIÓ
let path:Text := "swing.sla"
let data:Text := "SLA1 800 1;bone 0 -1 32 32 0;bind 2 0 4 4;key 0 0 32 32 -30;key 0 400 32 32 30;event 400 7"
run ok:Bool := (R.DefineAnimation [] [path data] [])
run clip:I32 := (R.OpenAnimation [] [path] [])
run posed:Bool := (R.ApplyAnimation [actor clip elapsed] [] [])
run count:I32 := (R.EventCount [clip previous elapsed] [] [])
A bind helyét előbb töltsd fel SetPart hívással. previous kezdetben -1, az idő abszolút ms.
EventInfo [clip previous elapsed index field] mező 0 eseményazonosító, 1 abszolút idő.
AnimationInfo [clip field] 0–5 időtartam, ismétlés, csontok, kulcsok, kötések, események.
A klipet Release hívással engedd el. Ellenőrzés: sla-check vagy --ai-guide sla.

M20.7 · CSONTVÁZ
run root:Bool := (R.SetBone [actor 0 -1 32 32 0] [] [])
run arm:Bool := (R.SetBone [actor 1 0 8 0 0] [] [])
run bind:Bool := (R.BindPart [actor 2 1 4 4] [] [])
run keyA:Bool := (R.BoneKey [actor 1 0 8 0 -30] [] [])
run keyB:Bool := (R.BoneKey [actor 1 500 8 0 30] [] [])
run pose:Bool := (R.Pose [actor elapsedMs 1000] [] [])
A csont 0–31, szülője kisebb index vagy -1. A slot már legyen beállítva.
A szög fokban jobbra nő. Az idő ms, a periódus 0 egyszeri lejátszás.
BonePoint [actor bone x y axis] csatlakozási pont a vásznon, axis 0 X, 1 Y, 2 szög.
ClearBoneKeys visszaállítja a csont alaphelyzetét.

M20.6 · ÖSSZETETT KARAKTER
run actor:I32 := (R.Composite [64 64] [] [])
run equipped:Bool := (R.SetPart [actor 2 0 20 10 16 24 5 0 0] [name] [])
run shown:Bool := (R.Sprite [actor 0 0 256 256] [] [])
A SetPart sorrendje: karakter, hely 0–31, képkocka, x, y, szélesség, magasság, réteg, fok, tükör.
A név egy kész virtuális sprite. Állóképnél bal felső sarok, atlasznál origó.
A PartFrame képkockát vált, a RemovePart eltávolít egy részt. A karaktert Release zárja.

M20.5 · ATLASZ
SLS1 8 8;loop 1;frame 90 4 8;pixel 2 3 #FFFFFFFF;frame 120 4 8;pixel 4 3 #FFFFFFFF
A fejléc egy képkocka mérete. frame idő_ms origóX origóY. loop 0 megáll az utolsón.
run n:I32 := (R.FrameCount [] [name] [])
run idx:I32 := (R.FrameAt [elapsedMs] [name] [])
run ms:I32 := (R.FrameInfo [idx 0] [name] [])
run shown:Bool := (R.DrawFrame [tex idx x y w h] [name] [])
FrameInfo mezők 0–8: ms, origóX, origóY, atlaszX, atlaszY, szélesség, magasság, teljes idő, ismétlés.
A DrawFrame a méretezett origót az x,y pozícióba teszi. A tex az OpenSprite eredménye.

M20.4 · PIXEL ART
SLS1 16 16;pal A #FF8800FF;template gem .A./AAA/.A.;layer 2 220;stamp gem 2 2 12 12 90 1;layer 1;row 0 0 A.A
A pont kihagyott pixel. A pal kulcsa egy ASCII betű vagy számjegy.
layer z [alfa] 0–255, növekvő z, azonos szinten forrássorrend. Az alfa parancsonként hat.
stamp név x y [szélesség magasság [fok tükör [sx sy sw sh]]]
Kivágás, tükrözés (0 nincs, 1 vízszintes, 2 függőleges, 3 mindkettő), forgatás
(0/90/180/270 fok jobbra), majd nearest-neighbor méretezés.

M20.3 · PÁRHUZAMOS KÉPGENERÁLÁS
run ticket:I32 := (R.DefineSpriteAsync [] [name data] [])
run tex:I32 := (R.AwaitLoad [ticket] [] [])
Az R.OpenSpriteAsync [] [name] [] a futó kéréshez is csatlakozik.
StreamBudget mellett Preload és képkockánként StreamStep, majd LoadStatus=1 esetén Activate.
Minden jegyet egyszer vegyél át vagy törölj CancelLoad hívással. A kész textúrát Release zárja.

M20.2 · VIRTUÁLIS SPRITE
use std.console.resources as R, fx [console.write]
let name:Text := "lamp.sls"
let data:Text := "SLS1 8 8;circle 4 4 3 #FF9900FF"
run ok:Bool := (R.DefineSprite [] [name data] [])
run tex:I32 := (R.OpenSprite [] [name] [])
A 0 hibát jelez. A textúra R.Sprite vagy R.DrawMesh bemenete lehet.
Minden sikeres megnyitás után run released:Bool := (R.Release [tex] [] [])
Azonos képtartalom és méret közös textúrát használ. A név a VM végéig él.

M19 KIADÁS · OFFLINE AI HELP
--ai-guide threads a belépési pont. Témák: jobs, loading, assets, physics, navigation, motion, profiling. A --ai-guide json adja a témák és műveletek jegyzékét. Az --api-json az irányadó a pontos aláírásokhoz.
Alapértelmezésben a főszál is része a keretnek. Mérj --single-thread és --threads 2/4 mellett azonos jelenettel. A képkockát, a világállapotot és a fájlokat a főszál kezeli. Ellenőrizd a kérések állapotát és szabadítsd fel az azonosítókat. A munkaszál nem örökli a gazda jogosultságait.

JÁTÉKKÓD ÉS PÁRHUZAMOSSÁG

M19.17 – Az examples mappában a ParallelDemo (View), AsyncResourceDemo (Main), ParallelRenderDemo (Main) és ParallelPhysicsDemo (Main) belépéseihez --allow console.write szükséges. A Quick nyolc képkockás próba. A kombinált csomagban python tools/thread_demos.py --threads 4 --quick futtatja a négy jelenetet.

M19.16 – Többszálú szoftveres mérés a make thread-benchmark paranccsal. A futtatható Zorin-csomag indítása python3 Sunless-M19.16-J4025.pyz. A jelentés ellenőrzéséhez --verify FÁJL.json. A p95 itt a CPU rajzolási időre vonatkozik. A --smoke nem referenciaeredmény. A J4025 mérés fájlja docs/benchmarks/m19.16-zorin-j4025.json. A legjobb szálkeret jelenetfüggő. Lásd docs/roadmap/M19.16.md.

M19.15 – A SUNLESS_PROFILE=json-v3 környezeti változóval a VM a hibakimenetre írja a szálak CPU-idejét, feladat- és várakozási időket, gyorsítótár-, betöltési és rajzolási adatokat. Összesítés: python -B tools/engine_profile.py meres.json. A Frame hívás ideje nem teljes képkockaidő. Lásd docs/roadmap/M19.15.md és examples/ProfilerDemo.sun.

M19.14 – use std.console.motion as M, fx [console.write], --allow console.write. (M.Step [steps] [tracks bursts] []) két List<I32> bemenettel. Animációs hetesek (időtartam, mód, fázis, szünet, képszám, kezdőérték, végérték), effekt hetesek (x, y, mód, mag, darabszám, élet, kor). (M.Track [i field] [] []) mezői 0–4 fázis, időpont, képindex, lineáris érték, határátlépések. (M.Burst [i field] [] []) kor, élő darabszám, lejárat. (M.Spark [i j field] [] []) x, y, tx, ty, sugár, fényerő. A gazda írja vissza a fázist és kort a következő lépéshez. (M.Clear [] [] []) felszabadít. Lásd examples/ParallelMotion.sun.

M19.13 – NPC és A* útkeresés. use std.console.navigation as N, fx [console.write], --allow console.write. (N.Snapshot [8 8 1] [cells] []) 64 bájtos pályához, 1 a fal. (N.Plan [world] [agents] []) List<I32> négyesekkel (start, cél, Manhattan-sugár, járőrpont vagy -1), illetve (N.PathAsync [world start goal] [] []) egy úthoz. Nulla azonosító hiba. Ha (N.Status [ticket i] [] []) értéke 1, akkor (N.Next [ticket i fresh current] [] []) adja a következő lépést, -1 esetén tervezz újra. Minden azonosítóhoz kell N.Release. Lásd examples/ParallelNavigation.sun.

M19.12 – Sok független testhez használj use std.console.physics as P importot, fx [console.write] hatást és --allow console.write engedélyt. run count:I32 := (P.Step2D [] [bodies walls] []), mindkét lista List<I32>. Testenként x y w h vx vy ax ay, statikus falanként x y w h. Step3D esetén x y z sx sy sz vx vy vz ax ay az, falanként az első hat mező. Azonos időlépést és egész egységeket használj. A mozgó testek egymással nem ütköznek. Negatív count esetén a régi eredmény marad. Siker után Target [i] (-1 szabad), Time [i] (milliomodrész), Position [i axis], Velocity [i axis], Normal [i axis] és Candidates [i] kérhető le. A tengelyek 0-tól indulnak. A P.Clear [] [] [] Bool értéket ad. Minta az examples/ParallelPhysics.sun fájlban.

M19.11 – A világítás és az árnyéktérképek automatikusan használják a közös munkaszálakat. A főszálon hívd a Begin3D, PointLight3D, BeginShadow3D műveleteket ebben a sorrendben. Küldd be az árnyékvetőket, hívd az EndShadow3D műveletet, majd rajzold meg a látható jelenetet. A később felvett fényekhez nem készül árnyéktérkép. A SUNLESS_SHADOWS értéke off, sun vagy full lehet. Példa az examples/LanternPass.sun fájlban.

M19.10 – A szoftveres 3D rajzoló automatikusan párhuzamosítja a modellkötegek geometriai és UV-feldolgozását, valamint a nagy háromszögek raszterizálását. A főszálon add ki a rajzolási parancsokat. Rajzold először a takaró felületeket, majd a részben áttetszőket távolról közelre. A teljesen átlátszó textúraminta nem ír mélységet, a részben áttetsző igen. A --threads auto, --threads 4 és --single-thread a 3D rajzolásra is vonatkozik. Példa az examples/TiledGates.sun fájlban.

M19.9 – A szoftveres 2D rajzoló automatikusan csempékre bontja a nagy téglalapokat, köröket, sprite-okat, csempetérképeket és szövegmaszkokat. A rajzolási hívásokat a főszálon, a kívánt rétegsorrendben add ki. A P.Job célja továbbra is tiszta skaláris számítás legyen. A --threads auto, --threads 4 és --single-thread a rajzolásra is vonatkozik. A kis műveletek és a vonalak sorosak. Példa az examples/TiledSky.sun fájlban.

M19.8 – Fokozatos betöltéshez a std.console.resources modulban indítás előtt kérj keretet: run configured:Bool := (R.StreamBudget [8388608 4 3] [] []). A paraméterek bájtban, munkaszeletben és ezredmásodpercben értendők. Csak siker esetén lesznek az új Async erőforráskérések késleltetettek. A kérés után run queued:Bool := (R.Preload [ticket 200] [] []) ad prioritást (0–255, nagyobb előbb). Képkockánként egyszer hívd a run issued:I32 := (R.StreamStep [] [] []) műveletet, különben az előtöltés nem halad. A run percent:I32 := (R.LoadProgress [ticket] [] []) eredménye 100 kész állapotnál, negatív hibánál. A kész kérést Activate, a hibásat CancelLoad zárja le. Az AwaitLoad blokkolhat. A Release után gyorsítótárazott adatok méretét a CachedBytes, a felszabadítható adatok törlését a TrimCache kezeli. Példa az examples/Streaming.sun fájlban.

M19.7 – Háttérbetöltéshez use std.console.resources as R, fx [console.write] és --allow console.write kell. Példa: run ticket:I32 := (R.TextureAsync [w h] [pixels] []), ahol pixels típusa Bytes. MeshAsync, IndexedMeshAsync és OpenModelAsync a szinkron változatokkal azonos bemenetet kap. A BufferAsync [] [data] [] bájtpufferét aktiválás után a BufferByte [handle index] [] [] olvassa. A fájlolvasás és a DefineModel továbbra is szinkron.
Csak pozitív ticket használható. Játékhurokban képkockánként kérdezd le: run state:I32 := (R.LoadStatus [ticket] [] []). 0 esetén folytasd a képkockát, 1 esetén run handle:I32 := (R.Activate [ticket] [] []). Hibánál vagy elhagyott kérésnél run stopped:Bool := (R.CancelLoad [ticket] [] []). Betöltőképernyőn használható a blokkoló run handle:I32 := (R.AwaitLoad [ticket] [] []). Az aktivált pozitív handle minden megszerzéséhez egy R.Release kell. Legfeljebb 32 lezáratlan kérés lehet. Minta az examples/AsyncResources.sun fájlban.

M19.6 – Egyfájlos párhuzamos számításhoz használj use std.console.parallel as P importot, a hívón fx [console.write] hatást és futtatáskor --allow console.write kapcsolót. A cél ugyanabban a fájlban lévő tiszta pub proc legyen egyetlen I32 bemenettel, fx [] hatással és I32 eredménnyel. A rajzolás és az objektumok maradjanak a főszálon.
A name egy Text változó a cél pontos nevével. A hívások alakja run job:I32 := (P.Job [] [name] []), majd run ticket:I32 := (P.Async [job 1000 30000] [] []) vagy run ticket:I32 := (P.Parallel [job 30000] [inputs] []). Az inputs típusa List<I32>. A 30000 az elemenként előre levont utasításkeret. Legfeljebb 32 elemet tarts egyszerre. A nulla azonosító elutasítást jelent.
Az eredményt bemeneti sorrendben kérd le. run answer:I32 := (P.Await [ticket 0] [] []) után run state:I32 := (P.Status [ticket 0] [] []). Csak az 1 siker. A 0 folyamatban lévő munkát, a negatív érték hibát vagy megszakítást jelez. Megszakításhoz run stopped:Bool := (P.Cancel [ticket] [] []), végül mindig run freed:Bool := (P.Release [ticket] [] []). A --single-thread mód sorosan is működik. Minta az examples/ParallelDemo.sun fájlban.
M19.5 – A vm-batch külön parancssori művelet. A .sun forráson belül a fenti modul hívásait használd.

M19.4 – A natív C-motor rangsorolt mutexeket, atomi számlálókat, szemaforokat és újrahasználható szinkronizációs pontokat kezel. A --sync-info próbában visits = threads, sum = 7 × threads, snapshot_bytes_after = 0. Az utolsó mező csak a megosztott adatmásolatok foglalását méri. A VM objektumai és grafikus azonosítói a tulajdonos szálon maradnak.

M19.3 – A --jobs-info 64 részösszeget és egy függő összesítést futtat. A várt eredmény jobs = 65, edges = 64, checksum = 50000005000000. Az active_lanes a ténylegesen dolgozó szálak száma, futásonként változhat. Az ütemező három prioritást kezel.

M19.2 – A --pool-info két natív számítási körrel ellenőrzi a munkaszálak újrafelhasználását. A workers nem tartalmazza a főszálat. Egyszálú módban 0 a helyes érték. A fallback indítási hiba miatti soros működést jelez.

M19.1 – A --cpu-info szálindítás nélkül mutatja a folyamathoz elérhető fizikai magokat, logikai processzorokat és a választott keretet. A --threads auto az alap, a --threads N 1–256 közötti egész számot fogad el. A keret a főszálat is tartalmazza, és az elérhető logikai processzorok száma korlátozza. A --single-thread a --threads 1 rövidítése. Egyszerre egy beállítást adj meg a run, exec vagy a választott diagnosztikai parancs előtt.

A következő sorok terminálparancsok. A négy diagnosztika külön fut, egyikhez sem kell játékfájl. Windows PowerShellben használd a .\sunless.exe indítót, Linuxon ugyanott a ./Sunless parancsot.

.\sunless.exe --cpu-info
.\sunless.exe --threads 4 --pool-info
.\sunless.exe --threads 4 --jobs-info
.\sunless.exe --single-thread --sync-info
.\sunless.exe --threads auto --allow console.write run Game.sun

A diagnosztika a motor működését vizsgálja. A játék helyességét külön ellenőrizd, gyorsulást csak azonos jelenettel végzett mérés alapján állíts. A korábbi jogosultságok és VM-korlátok továbbra is érvényesek.

M16.7 – Linuxon ./Sunless nyitja a közös sunapps menüt (X11, szoftveres rajzolás). Windows alatt sunlessapps.exe. Egyfájlos modellhez use std.console.resources as R és fx [console.write] kell. A Main elején hozz létre két Text értéket, file = "tower.slm" és model = "SLM1 box -40 -40 -40 40 40 40 16711680". Egyszer hívd meg a run ok:Bool := (R.DefineModel [] [file model] []) műveletet, majd siker esetén run mesh:I32 := (R.OpenModel [] [file] []). A nulla hibát jelez. Rajzolj R.DrawMesh segítségével, végül R.Release. A név csak a VM-ben él. Minta a sunapps/Beacon.sun.

M16.6 – Windows grafikus futtatásnál a run vagy exec előtt válassz megjelenítőt. A --renderer software az alapértelmezés. A --renderer opengl OpenGL 3.3 Core Profile támogatást követel, a --renderer auto először ezt próbálja és szükség esetén szoftveres módot választ. A --allow console.write jogosultság külön kell. A textúrázott 3D és az árnyékok számítása szoftveres marad.

M16.5 – Megbízható saját programhoz a sunless --vm-unlimited --allow console.write run Game.sun parancs kikapcsolja a lépésszámlálási korlátot, és igény szerint növeli a VM objektumtárát és hívási vermét. A gép memóriája elfogyhat. Ha csak több futásidő kell, használd a --steps 0 kapcsolót. A --timeout-ms külön megadható. A jogosultságok és a kezelt alkalmazások korlátai megmaradnak.

M16.4 – A hivatalos referenciahardver Intel Celeron J4025 és Intel UHD Graphics 600. Zorin OS-en a python3 Sunless-M16.4.pyz paranccsal mérj. A Windows-csomag hardware mappájában futtasd a py -3 -B hardware.py parancsot. A JSON jelentésből együtt közöld a géptípust, a p95 képkockaidőt és a folyamat csúcsmemóriáját. A control eredmény más gépre vonatkozik. A mért CPU-időből ne állíts tényleges kijelzési FPS-t.

M16.3 – Oktatójátékhoz nézd meg az examples/engine/src/MathMage.sun belépési pontot. A MageRules generálja a feladatokat, a MageArt rajzol, a MageBook kezeli a save:0 mentést. Teszteld külön a Problem 0 1 és a Check 7 7 hívást. Saját játékhoz adj egyedi alkalmazásazonosítót az examples/engine/math-mage.json mintája alapján, így a mentések elkülönülnek.

M16.2 – Gyermekprofilnál a Család menüben engedélyezd a megfelelő játékverziót. A PIN-kódot csak a szülői felületen kérd. A Math Mage eredményeit profil és művelet szerint ellenőrizd. Az újrapróbálkozás is válasznak számít.

M16.0–M16.1 – A sunlessconsole.exe teljes képernyős indítójából F2-vel nyisd meg a játéktárat. Offline telepítéshez válaszd a packages/MathMage.sunapp csomagot. Önálló forrásokhoz a sunlessapps.exe melletti sunapps/ mappát használd. Az R frissíti a listát, a C ellenőrzi a kijelölt programot, az Enter elindítja. A Benchmark_easy.sun és a Benchmark_heavy.sun 20 másodperces fraktálpróba, a Benchmark_long.sun több jelenetet futtat.

M15.5 – Helyi modellválasztáshoz olvasd el a sunless --ai-guide models útmutatót. A mért fordítási siker mellett nézd meg a sikeres teszteket, a javítási költséget és a betöltött modell memóriaigényét is. A mérés csak a rögzített feladatokra vonatkozik. A játék futtatásához nincs szükség modellre vagy Ollamára.

M15.4 – Kérésből készített játékhoz olvasd el a sunless --ai-guide gamegen témát. Helyben a create három játéktípust generál. Egyedi ötlethez a brief feladatára pontosan három mezővel válaszolj JSON-ban. A source egyetlen module Game kezdetű forrás, a tests az M15.3 tesztterv objektuma, a title a cím. A válaszba ne tegyél parancsot, jogosultságot vagy célútvonalat. Javítás után új review kell. A játékosnak mutasd meg az ellenőrzés eredményét, a kért hatást és az ellenőrzőösszeget. Engedélyt kizárólag a felhasználó adhat.

M15.3 – A sunless --ai-guide pipeline ismerteti az automatizált ellenőrzést. A python tools/pipeline.py examples/templates/desktop/Tasks.sun a forrás melletti tests.json és app.json alapján dolgozik. Az ok, stage, tests és hiba esetén a diagnostic mezőt vizsgáld. Csak siker esetén kérj új .sunapp fájlt a --output kapcsolóval. A teszttervben a belépési pont argumentumai és elvárt eredménye I32 vagy Bool értékek. Tartsd meg a teszteket, a jogosultságokat és a korlátokat a hiba javításakor.

M15.2 – Kis játékhoz kérd a sunless --ai-guide game, asztali alkalmazáshoz a sunless --ai-guide desktop témát. Az examples/templates megfelelő almappáját másold új helyre. A Main megnyitja az interaktív ablakot. Automatizált ellenőrzéshez válassz tiszta belépési pontot vagy pozitív képkockaszámot. Saját kiadáshoz adj új alkalmazásazonosítót és frissítsd a csomagleírót.

M15.1 – Válassz feladatot a sunless --ai-guide list vagy a géppel olvasható sunless --ai-guide json alapján. Csak a szükséges témát kérd le, például sunless --ai-guide input. A művelet teljes neve az API-ban kereshető, a forrásban a modul importált álnevét használd. A példák elérési útja a csomag gyökeréhez viszonyított.

M15.0 – A telepített verzió szabványos műveleteit a sunless --api-json paranccsal kérdezd le. A spec/api/catalog.json symbols objektumában teljes név alapján keress, például std.console.input.Bind. Kövesd a parameters sorrendjét és mode mezőit, ellenőrizd a kind, result és effects értékeit. A binding null értéke Sunlessben megírt függvényt jelöl. Az examples/engine önálló moduljait a forrásukban keresd.

M14.5 – Adatcseréhez a gazdán használd a python tools/sunapp.py import ID save:0 FILE vagy export ID save:1 FILE parancsot leállított alkalmazással. Az importhoz fs.read, az exporthoz fs.write kell a csomagban. A vendég a save:0–save:3 helyeket olvassa és írja. A PNG belül RGBA8 SLAS, az AIFF PCM WAV, a szöveg UTF-8. A convert SOURCE TARGET önálló átalakítást végez. Lásd docs/roadmap/M14.5.md és Exchange.sun.

M14.4 – A python tools/sunapp.py install Game.sunapp után a list kiírja az azonosítót és a szükséges jogosultságokat. A launch ID parancsnál minden kért jogosultsághoz külön --grant argumentum kell. A konzolos programhoz például --grant console.write. Külön terminálból status, suspend, resume, stop, leállítás után update ID NEW.sunapp vagy remove ID használható. A felfüggesztés beleszámít az időkorlátba. Lásd docs/roadmap/M14.4.md.

M14.3 – A tools/sunapp.py pack app.json uj.sunapp --source Game.sun a meglévő önfordítóval készít SUNAPP1 csomagot. Az app.json minta a docs/roadmap/widget-app.json. A permissions a Main hatásainak pontos, rendezett listája, a limits minden eleme pozitív. Csak a felsorolt assets fájlok kerülnek a csomagba. Ellenőrzéshez használd a verify vagy inspect parancsot. A csomag nem ad futtatási engedélyt. Lásd docs/roadmap/M14.3.md.

M14.2 – Az Interface modult L néven importáld. Az L.Inset és L.Grid logikai HUD-koordinátákból számítja a vezérlők helyét. Az L.Cycle csak az engedélyezett elemek között léptessen. A W.PollPad előző mintáját kontrollerenként tárold, kezdetben L.Neutral. A W.StyledField, StyledRow, StyledButton és StyledDialog témája L.Palette. A T.Insert egyesíti a magyar magánhangzókat a külön bevitt ékezetekkel. Lásd docs/roadmap/M14.2.md.

M14.1 – A WidgetDemo.sun mellé másold a TextField, Controls, Interface és Widgets helyi modulokat az examples/engine/src könyvtárból. A mező 32 Unicode-kódpontot kezel. Képkockánként egyszer hívd a W.Mouse műveletet, a W.TypeIn csak az aktív mezőn fusson. Nyitott párbeszédablaknál kizárólag a C.Decide kezelje az eseményeket. A D.Glyph az API 1.4.0 része.

M14.0 – Egységes bevitel (API 1.3.0)
use std.console.input as I
A G.Frame előtt kösd az akciókat az I.Bind művelettel. Minden sikeres G.Frame után egyszer olvasd be a Started, Ended és TextAt eseményeket. Az I.Action a nyomva tartást jelzi. A gombok kódjai és a példa a docs/roadmap/M14.0.md és InputDemo.sun fájlban találhatók.
pub proc Down in [code:I32] read [] edit [] fx [console.write] out Bool
pub proc Pressed in [code:I32] read [] edit [] fx [console.write] out Bool
pub proc Released in [code:I32] read [] edit [] fx [console.write] out Bool
pub proc Bind in [action:I32 slot:I32 code:I32] read [] edit [] fx [console.write] out Bool
pub proc Action in [action:I32] read [] edit [] fx [console.write] out Bool
pub proc Started in [action:I32] read [] edit [] fx [console.write] out Bool
pub proc Ended in [action:I32] read [] edit [] fx [console.write] out Bool
pub proc Connected in [pad:I32] read [] edit [] fx [console.write] out Bool
pub proc Axis in [pad:I32 axis:I32] read [] edit [] fx [console.write] out I32
pub proc Wheel in [] read [] edit [] fx [console.write] out I32
pub proc TextCount in [] read [] edit [] fx [console.write] out I32
pub proc TextAt in [index:I32] read [] edit [] fx [console.write] out I32
pub proc Overflow in [] read [] edit [] fx [console.write] out Bool
pub proc MouseX in [] read [] edit [] fx [console.write] out I32
pub proc MouseY in [] read [] edit [] fx [console.write] out I32
pub proc DeltaX in [] read [] edit [] fx [console.write] out I32
pub proc DeltaY in [] read [] edit [] fx [console.write] out I32

M13.7 – A VoxelDemo.sun a Voxels, VoxelMesh és VoxelSave helyi modulokat használja. A 8×8×8 világban 0 a levegő, 1–255 a tömör anyag. V.Edit ellenőrzi a korábbi anyagot. M.Build chunkonként generál lapokat, true esetén greedy összevonással. S.Save és S.Load a save:0 helyet használja, külön gazdaengedéllyel. Lásd docs/roadmap/M13.7.md.

M13.6 – A NavigationDemo.sun a helyi Navigation, Frontier és TileGrid modulokkal dolgozik. Az N.Begin a térképet, egyetlen falazonosítót és a sorfolytonos kezdő- és célindexet kapja. Az N.Advance egy hívásban legfeljebb a megadott számú cellát vizsgálja. A 0 állapot folytatható keresést, 1 megtalált útvonalat, 2 elérhetetlen célt jelent. Negatív eredménynél kezeld a hibát. A keresés közben ugyanazt a változatlan Bytes térképet add át. Térképváltozáskor indíts új keresést. Az N.Route mindkét végpontot tartalmazza. Az N.Follow egy cellával lépteti az útvonal kurzorát. Lásd docs/roadmap/M13.6.md.

M13.5 – A többfájlos SpellDemo.sun az Effects, Sigil, EffectDraw és GameLoop helyi modulokat használja. Az E.Clear négy helyet ad, egy E.New effekt 1–32 részecskét és 1–240 lépésnyi élettartamot kap. Az E.Emit eredménye 0–3 siker esetén, -1 hibás kérésnél és -2 telítettségnél. Rögzített lépésekben frissíts, képkockánként egyszer rajzolj. A Sigil.Advance 1 értékkel jelzi a kisülést. Az EffectDraw a console.write hatást és futtatási engedélyt igényli. Lásd docs/roadmap/M13.5.md.

M13.4 – A többfájlos AnimationDemo.sun a helyi Animation és Tween modulokkal dolgozik. Az A.Advance lépésszámot kap a GameLoop.Frame steps mezőjéből. Az A.Play a sprite-lap lejátszóját hozza létre, az A.Sample eredményét ellenőrzés után add át a D.Region műveletnek. Az A.Start transzformációhoz is használható. A W.Pose forgása fordulatban értendő, a W.Sample 2–64 rendezett kulcsból ad helyi mátrixot. Az AnimatedScene.Advance a jelenetet és az órát együtt frissíti, ugyanazt az órát ne léptesd kétszer. Lásd docs/roadmap/M13.4.md.

M13.3 – A PhysicsDemo.sun helyi Collision3D, Terrain3D és Character3D modulokat használ. A pozitív Y felfelé mutat. A C.Block a legkisebb koordinátájú sarkot és a pozitív méretet várja. A C.Ray és C.Sweep elmozdulást kap. A karaktert rögzített lépésenként egyszer frissítsd a K.Step eljárással, az ugrást csak gombnyomáskor add át. A Terrain3D.Build pozitív vastagságokból épít legfeljebb 256 lépcsőzetes oszlopot. Az üres eredmény hibát jelez. Lásd docs/roadmap/M13.3.md.

M13.2 – A többfájlos CollisionDemo.sun a Collision2D, SceneCollision és TileGrid helyi modulokat használja. A C.Rect bal felső sarkot és pozitív méretet kap, a C.Segment kezdőpontot és elmozdulást. A Hit.code értéke -1 hibánál, 0 szabad útnál és 1 találatnál. A C.Sweep és a G.Move a mozgó befoglaló téglalap megállási helyét adja. Az állapotot a játék frissíti. A C.Trigger vagy a G.Trigger számára a ténylegesen megtett elmozdulást add át. A G.Grid legfeljebb 1024 egybájtos cellát kezel. A használatot és a modulfüggőségeket a docs/roadmap/M13.2.md ismerteti.

M13.1 – A többfájlos SceneDemo.sun a Scenes és a Transform helyi modulokat használja az examples/engine/src mappából. Másold melléjük a docs/roadmap/M13.1.md szerinti függőségeket. Egy jelenetben 8 entitás fér el, sikertelen Spawn eredménye (A.Root). Az A.Id csak a saját játékpéldányában használható. A játék active mezőjéből kiolvasott jelenetet módosítás után írd vissza. Képkockánként egyszer hívd az A.Advance eljárást, ez a rögzített lépéseket is elvégzi. Sikeres váltáskor új, üres jelenet jön létre. A régi azonosítókat és a korábbi jelenet másolatát engedd el.

M13.0 – Többfájlos játékhoz másold az examples/engine/src/GameLoop.sun modult a belépő fájl mellé (use GameLoop as L). Ez helyi modul. Az egyfájlos Sunless Apps játékokhoz ne feltételezd a jelenlétét.
A ciklus előtt var clock:L.Clock := (L.Start 60). A G.Frame 0 értékénél lépj ki. Egyébként run frame:L.Frame := (L.Advance [ms] [] [clock]). Ellenőrizd a code mezőt. Pontosan steps alkalommal frissíts állandó dt másodperccel, majd egyszer rajzolj. Az alpha ezredrészt jelöl. L.Pause és L.Stop új órát ad vissza. Lásd LoopDemo.sun és docs/roadmap/M13.0.md.

A végén megadott játékötletet kizárólag Sunless nyelven valósítsd meg. Adj teljes, önálló Game.sun fájlt, majd rövid indítási és irányítási útmutatót. Ne keverj bele Python, JavaScript, C vagy Rust kódot, külső motort, pszeudokódot vagy kitalált API-t. Külső fájl nélkül is lehessen játszani, ha nem adtam erőforrásokat. A sablon szerkezetét kövesd, a játékszabályokat az ötletemhez igazítsd.

API-KOMPATIBILITÁS
• A gazdaműveletek API-verziója 1.4.0. A telepített verziót a .\sunless.exe --api-version írja ki. A nyelv verziója és az SLB4 formátum ettől független.
• Ha a játék API 1.0.0-t igényel, a parancs elé tedd a --require-api 1.0.0 kapcsolót. A --isolate-ms mindig első marad. SL-V002 esetén ellenőrizd a verzióigényt. A kapcsoló nem ad jogosultságot és nem választ grafikus hátteret.
  .\sunless.exe --require-api 1.0.0 --allow console.write run Game.sun
• A use std.text as S importtal a S.ByteLength, S.IsEmpty és S.Equal is használható. A ByteLength az UTF-8 bájtok számát adja vissza U64-ként.

FUTTATÁS ÉS KORLÁTOK
• A rajzoláshoz és a bemenethez az alább felsorolt Sunless-modulokat használd. A motor kezeli a képfelületet, a képkeverést és az ablak eseményeit.
• A kapcsolókat a run vagy exec elé írd. A --steps 0 csak az utasításkorlátot kapcsolja ki. A --timeout-ms az eltelt időt, a --heap-mib a VM objektumainak memóriáját (1–32 MiB), a --max-frames a hívási mélységet (1–128) korlátozza. A --native-calls a gazdaműveletek számát, a --io-bytes az olvasás és írás összesített bájtjait szabályozza.
• Windowson a --isolate-ms az első kapcsoló legyen. A határidő végén a gazda leállítja a külön folyamatot. Ez önmagában nem teszi biztonságossá az ismeretlen kódot.
  .\sunless.exe --isolate-ms 65000 --timeout-ms 60000 --allow console.write run Game.sun

TEXTÚRÁK ÉS MODELLEK GYORSÍTÓTÁRA (API 1.1.0)
• A modulhoz használd a --require-api 1.1.0 és --allow console.write kapcsolót. Egyszer regisztrálj a ciklus előtt. A 0 azonosító hibát jelent. Minden sikeres regisztrációhoz tartozzon egy Release, azonos tartalom esetén is. Ne ments azonosítót fájlba.
• A Texture adata pontosan szélesség × magasság × 4 bájt RGBA. A Sprite első paramétere az azonosító. A Mesh adata háromszögenként három (x,y,z) csúcs és egy szín, vagy három (x,y,z,u,v) csúcs és egy szín. Minden szám 32 bites, little-endian sorrendű. A DrawMesh textúrája sima háromszögnél 0, UV esetén érvényes textúraazonosító. Hívd a Begin3D után.
• A keret legfeljebb 256 bejegyzés és 16 MiB. A LimitBytes az aktuális bájtkeretet adja. A részletes példa a docs/roadmap/Resources.sun fájlban található.
use std.console.resources as R
pub proc Texture in [width:I32 height:I32] read [pixels:Bytes] edit [] fx [console.write] out I32
pub proc DefineModel in [] read [name:Text source:Text] edit [] fx [console.write] out Bool
pub proc OpenModel in [] read [name:Text] edit [] fx [console.write] out I32
pub proc Mesh in [faces:I32] read [vertices:Bytes] edit [] fx [console.write] out I32
pub proc Sprite in [texture:I32 x:I32 y:I32 w:I32 h:I32] read [] edit [] fx [console.write] out Bool
pub proc DrawMesh in [model:I32 texture:I32 x:I32 y:I32 z:I32] read [] edit [] fx [console.write] out Bool
pub proc Release in [handle:I32] read [] edit [] fx [console.write] out Bool
pub proc UsedBytes in [] read [] edit [] fx [console.write] out I32
pub proc LimitBytes in [] read [] edit [] fx [console.write] out I32

INDEXELT MODELLEK ÉS KÖTEGELÉS (API 1.2.0)
• A std.console.resources új hívásaihoz használd a --require-api 1.2.0 kapcsolót. Az IndexedMesh puffer elején az összes XYZ vagy XYZUV csúcs, utána háromszögenként három nullától induló csúcsindex és egy szín következik. Mindegyik mező 32 bites, little-endian sorrendű.
• A DrawBatch listája modellenként öt I32 értéket tartalmaz ebben a sorrendben (modell, textúra vagy 0, x, y, z). A count a modellek száma, legfeljebb 1024. Hívd a Begin3D után.
pub proc IndexedMesh in [vertices:I32 faces:I32] read [buffer:Bytes] edit [] fx [console.write] out I32
pub proc DrawBatch in [count:I32] read [commands:List<I32>] edit [] fx [console.write] out Bool

MENTÉS JÁTÉKOKHOZ
• Ha tartós mentést kérek, használd a use std.fs as Fs importot. A mentési helyek neve pontosan "save:0", "save:1", "save:2" vagy "save:3". A hívó proc hatáslistájában szerepeljen az fs.read, az fs.write vagy mindkettő a tényleges műveletek szerint.
pub proc ReadAll in [path:Text limit:U64] read [] edit [] fx [fs.read] out Result<Bytes,IoError>
pub proc WriteAll in [path:Text data:Bytes] read [] edit [] fx [fs.write] out Result<Unit,IoError>
    run found:Result<Bytes,IoError> := (Fs.ReadAll ["save:0" 4096] [] [])
    run saved:Result<Unit,IoError> := (Fs.WriteAll ["save:0" (take payload)] [] [])
• Az olvasási korlátot igazítsd az adatmérethez. Írás előtt készítsd el a Bytes típusú payload értéket. Kezeld mindkét Result értéket. Csak hiányzó mentésnél (IoError code 2) indulj alapértékekkel. Sérült adatot ne írj felül automatikusan. Mentéskor jelezd a hibát a játékosnak.
• A futtató két verziót őriz. A négy hely közös 8 MiB-os keretébe helyenként a nagyobbik rekord számít, a 60 bájtos fejléccel együtt. A saját játékadatok szerkezetét betöltéskor ellenőrizd. Minta a projektben a docs/roadmap/Visits.sun.
• A gazda adjon minden játékhoz külön, állandó azonosítót (1–30 karakter, a–z, 0–9, _ vagy -). A mentési gyökér már létezzen. Ne add hozzá a --allow-write kapcsolót, és ne adj olvasási jogot a mentési gyökérre vagy a szülőmappájára. A normál WriteAll továbbra sem ír felül meglévő fájlt.
• Megbízható, konzolt használó játék indítása PowerShellben
  New-Item -ItemType Directory -Force .\saves | Out-Null
  .\sunless.exe --steps 0 --allow console.write --save-root saves --save-app game1 run Game.sun

SUNLESS APPS
• Az indító nem ad mentési jogot. Mentést igénylő játékhoz add meg a fenti parancssori indítást.
• Önálló alkalmazást ments a sunapps/Game.sun fájlba. A module elé opcionálisan két fejlécsor kerülhet, # Title: és # Description: kezdettel. Az indító .\sunlessapps.exe, R frissít, C ellenőriz, Enter futtat. Csak megbízható programhoz használd.
• Az indítás megfelelője .\sunless.exe --steps 0 --allow console.write --allow-read sunapps run sunapps\Game.sun
• use std.fs as Fs esetén "." az olvasási gyökér. A ListDir csak közvetlen fájlneveket ad, linkek nélkül, UTF-8 bájtsorrendben. A NameAt nullától indexel. Result esetén kezeld az Err ágat vagy használj try-t megfelelő eredménytípusú proc-ban.
pub proc ListDir in [dir:Text] read [] edit [] fx [fs.read] out Result<List<Text>,IoError>
pub proc NameAt in [index:U64] read [names:List<Text>] edit [] fx [fs.read] out Result<Text,IoError>
    try names:List<Text> := (Fs.ListDir ["."] [] [])
    run first:Result<Text,IoError> := (Fs.NameAt [0] [names] [])

NYELV
• module Game az első kódsor, utána a use sorok. A # sorvégi megjegyzés. Kis- és nagybetű számít. Nincs fn, pub fn, let mut vagy kapcsos zárójel.
• Tiszta kifejezéshez op, utasításokhoz proc ... do ... give ... end. A pub teszi publikussá. Az op hívása (Fall star dt score), a proc hívása például run ms:I32 := (G.Frame [] [] []). Sorrendben az in értékek, a read kölcsönzések és az edit változók kerülnek a három kötelező zárójelpárba. Az fx felsorolja a hatásokat.
• let x:I32 := 3 rögzített kötés. var x:I32 := 3 után set x := (add x 1). Használj prefix műveleteket vessző nélkül (add sub mul div rem min max eq ne lt le gt ge and or not). Az (if feltétel igen nem) kifejezés, a when feltétel do ... else ... end utasítás. A ciklus alakja while feltétel do ... end. A return korán kilép, a give adja a végeredményt.
• Rekord és mezőfrissítés egy Pos típuson
  record Pos [x:I32 y:I32] end
  # A következő sorok egy proc do részébe kerülnek.
  var p:Pos := (make Pos [x := 1 y := 2])
  set p := (with p [x := (add (get p x) 9)])
  A mozgást állapotból és eltelt időből számold, majd rajzolj.
• Dinamikus tömbhöz List<T>. Ezt egy proc do részébe írd.
  var xs:List<I32> := (list<I32>)
  set xs := (append (take xs) 7)
  let n:U64 := (length xs)
  let first:I32 := (match (at xs 0) [Some [v] v] [None [] 0])
  Az index U64, nullától indul. Az at Option<T>-t ad. A take átadja a tulajdont, az átadott értéket új kötés vagy értékadás előtt ne használd. Sok entitásnál járd be a régi listát, az élő elemek frissített állapotát új listába gyűjtsd.

ENGINE 2D
Az alábbiak a beépített modulok aláírásai. Csak a szükséges use sorokat másold a program elejére, a pub proc deklarációkat ne definiáld újra.

use std.console.gfx as G
pub proc ToggleFullscreen in [] read [] edit [] fx [console.write] out Bool
pub proc Frame in [] read [] edit [] fx [console.write] out I32
pub proc Down in [key:I32] read [] edit [] fx [console.write] out Bool
pub proc Rect in [x:I32 y:I32 w:I32 h:I32 rgb:I32] read [] edit [] fx [console.write] out Unit

use std.console.draw as D
pub proc Camera in [x:I32 y:I32] read [] edit [] fx [console.write] out Unit
pub proc HudRect in [x:I32 y:I32 w:I32 h:I32 rgb:I32] read [] edit [] fx [console.write] out Unit
pub proc Region in [x:I32 y:I32 w:I32 h:I32 sx:I32 sy:I32 sw:I32 sh:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit
pub proc Tilemap in [x:I32 y:I32 cols:I32 rows:I32 tw:I32 th:I32 dw:I32 dh:I32 width:U64 height:U64] read [pixels:Bytes ids:Bytes] edit [] fx [console.write] out Unit
pub proc Sprite in [x:I32 y:I32 w:I32 h:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit
pub proc Glyph in [x:I32 y:I32 rgb:I32 cp:I32] read [] edit [] fx [console.write] out Unit
pub proc Label in [x:I32 y:I32 rgb:I32] read [message:Text] edit [] fx [console.write] out Unit
pub proc SetMouseCapture in [enabled:Bool] read [] edit [] fx [console.write] out Bool
pub proc MouseDeltaX in [] read [] edit [] fx [console.write] out I32
pub proc MouseDeltaY in [] read [] edit [] fx [console.write] out I32
pub proc Begin3D in [width:I32 height:I32 fov_deg:I32 cam_x:I32 cam_y:I32 cam_z:I32 yaw:I32 pitch:I32] read [] edit [] fx [console.write] out Unit
pub proc TriUV in [x1:I32 y1:I32 z1:I32 u1:I32 v1:I32 x2:I32 y2:I32 z2:I32 u2:I32 v2:I32 x3:I32 y3:I32 z3:I32 u3:I32 v3:I32 tint:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit
pub proc QuadUV in [x1:I32 y1:I32 z1:I32 u1:I32 v1:I32 x2:I32 y2:I32 z2:I32 u2:I32 v2:I32 x3:I32 y3:I32 z3:I32 u3:I32 v3:I32 x4:I32 y4:I32 z4:I32 u4:I32 v4:I32 tint:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit
pub proc PointLight3D in [x:I32 y:I32 z:I32 radius:I32 rgb:I32 percent:I32] read [] edit [] fx [console.write] out Unit
pub proc BeginShadow3D in [centerX:I32 centerZ:I32 span:I32 dx:I32 dz:I32] read [] edit [] fx [console.write] out Unit
pub proc EndShadow3D in [] read [] edit [] fx [console.write] out Unit
pub proc Tri3D in [x1:I32 y1:I32 z1:I32 x2:I32 y2:I32 z2:I32 x3:I32 y3:I32 z3:I32 color:I32] read [] edit [] fx [console.write] out Unit
pub proc Quad3D in [x1:I32 y1:I32 z1:I32 x2:I32 y2:I32 z2:I32 x3:I32 y3:I32 z3:I32 x4:I32 y4:I32 z4:I32 color:I32] read [] edit [] fx [console.write] out Unit
pub proc Circle in [cx:I32 cy:I32 radius:I32 rgb:I32] read [] edit [] fx [console.write] out Unit
pub proc Line in [x1:I32 y1:I32 x2:I32 y2:I32 rgb:I32] read [] edit [] fx [console.write] out Unit

use std.console.media as M
pub proc MouseX in [] read [] edit [] fx [console.write] out I32
pub proc MouseY in [] read [] edit [] fx [console.write] out I32
pub proc Button in [button:I32] read [] edit [] fx [console.write] out Bool
pub proc Tone in [hz:I32 ms:I32] read [] edit [] fx [console.write] out Bool

use std.console.audio as A
pub proc Load in [slot:I32] read [data:Bytes] edit [] fx [console.write] out Bool
pub proc Play in [slot:I32 volume:I32] read [] edit [] fx [console.write] out Bool
pub proc Stop in [slot:I32] read [] edit [] fx [console.write] out Bool
pub proc Unload in [slot:I32] read [] edit [] fx [console.write] out Bool
pub proc Loop in [slot:I32] read [] edit [] fx [console.write] out Bool
pub proc StopMusic in [] read [] edit [] fx [console.write] out Bool
pub proc MusicVolume in [percent:I32] read [] edit [] fx [console.write] out Bool
pub proc SfxVolume in [percent:I32] read [] edit [] fx [console.write] out Bool

ABLAK ÉS BEMENET
• Az első G.Frame nyitja meg a 600×400-as ablakot. Képkockánként egyszer hívd. Bemutatja az előző képet, feldolgozza a bemenetet, ezredmásodperceket ad vissza, bezáráskor 0-t. Cél 60 FPS. Korlátozd a dt-t. Ezredképpontban tárolt helyhez add hozzá a pixel/s sebesség és az eltelt ezredmásodpercek szorzatát. Rajzoláskor oszd 1000-rel.
• A G.Down egész Windows-kódokat vár. Bal 37, fel 38, jobb 39, le 40, W 87, A 65, S 83, D 68, E 69, M 77, N 78, P 80, Q 81, R 82, 1/2/3 49/50/51, Space 32, Enter 13, Ctrl 17, Esc 27. Kapcsolóhoz figyeld a lenyomás élét. Az F11 és Alt+Enter automatikus. Programból így válthatsz teljes képernyőre vagy vissza.
  run ok:Bool := (G.ToggleFullscreen [] [] [])
• M.MouseX és M.MouseY logikai koordináta, érvénytelen helyen -1. M.Button 1 bal, 2 jobb. A bal gomb állapotát így kérdezd le.
  run click:Bool := (M.Button [1] [] [])

RAJZOLÁS
• 3D sorrend képkockánként G.Frame, égbolt (G.Rect), D.Begin3D, tömör lapok, áttetsző víz, végül 2D HUD. A Begin3D csak a mélységet törli. Bal felső nézetablak 1..600 × 1..400, függőleges FOV 15..150 fok. Minden koordináta I32, 100 egység = 1 m, közeli sík 10. Jobbra +X, felfelé +Y, előre +Z. Yaw és pitch tizedfokban, pozitív jobbra és felfelé. A látható lapot a képen óramutató szerint add meg. A Quad3D átlója 1–3. Szín RGB vagy A×16777216 + RGB (A = 1..255, 0 tömör, előjeles I32). Példa a G.Frame után
  run view:Unit := (D.Begin3D [600 400 65 0 0 0 0 0] [] [])
  run peak:Unit := (D.Tri3D [-100 -70 300 0 90 300 100 -70 300 6549504] [] [])
  A C gomb kódja 67. Tereppélda examples/engine3d/SanctumTerrain.sun.
• Csak aktív 3D játékban kérj egérzárat. Menüben, szünetben és kilépéskor hívd meg false értékkel. Fókuszvesztéskor a gazda elengedi a kurzort. G.Frame után képkockánként egyszer alkalmazd a fizikai pixelben mért elmozdulást (jobbra és lefelé pozitív), ne szorozd meg dt-vel. A 2D játékok maradjanak az M.MouseX/Y és M.Button hívásoknál.
  run captured:Bool := (D.SetMouseCapture [(and playing aiming)] [] [])
  run dx:I32 := (D.MouseDeltaX [] [] [])
  run dy:I32 := (D.MouseDeltaY [] [] [])
• M10.5 világítás: D.Begin3D törli a fényeket és az árnyékokat. D.BeginShadow3D után csak az árnyékvetők geometriáját add meg, D.EndShadow3D után a látható jelenetet rajzold újra a talajjal együtt. A térkép a világ XZ síkján span oldalú négyzet. A nap sugarai (dx, -1000, dz) irányban haladnak. A pontfények világtérben működnek, legfeljebb 8 darab, pozitív sugár, RGB és 0..400 százalék erősség. Árnyékos pontfényhez a D.PointLight3D hívás a D.BeginShadow3D elé kerüljön. A hat irányú mélységtérképek a nap árnyékvetőivel közösen frissülnek. Árnyék nélküli fényt a D.EndShadow3D után adj hozzá. A fényforrást körülzáró világító burkot hagyd ki az árnyékvetőkből.
  run lamp:Unit := (D.PointLight3D [0 120 200 400 65535 125] [] [])
  run shadow:Unit := (D.BeginShadow3D [2000 2000 4800 850 450] [] [])
  run caster:Unit := (D.Tri3D [0 0 300 0 100 300 100 0 300 16777215] [] [])
  run done:Unit := (D.EndShadow3D [] [] [])
• D.TriUV / D.QuadUV: csúcsonként x y z u v, majd tint (fehér = 16777215), szélesség, magasság és külön read paraméterként felülről lefelé tárolt RGBA8 Bytes. 1000 UV-egység egy ismétlés, (0,0) bal fent. A nulla alfa nem ír mélységet. Példa 32×32-es textúrával a D.Begin3D után
  run wall:Unit := (D.QuadUV [-50 -50 200 0 1000 -50 50 200 0 0 50 50 200 1000 0 50 -50 200 1000 1000 16777215 32 32] [pixels] [])
• M10.3 – AZARISZ 3D (examples/engine3d/Azarisz3D.sun). TPS, három kaszt, dűnék, csontvázak és háromfázisú főellenfél. A Horizon hátulról előre rajzolja a tornyot, a forgószeleket, a homokfüggönyt, majd a piramisokat. Minden réteg külön D.Begin3D hívást és kameraeltolást kap. A Scene egy újabb D.Begin3D után közös mélységpufferrel rajzolja a játszóteret és a szereplőket. A függőleges tengely a Point.y, a harci Pos.y a világ Z koordinátája. Space ugrás, Shift (16) kitérés, Tab (9) vagy F (70) célrögzítés. Esc nyitja és zárja az angol Options menüt, ahol átállíthatod a mozgást, a képességeket, az egércélzást és a két hangerőt.
  Megbízható játékhoz a --steps 0 kikapcsolja az utasításkorlátot. Ismeretlen kódhoz tarts véges keretet (alapérték 1000000).
  .\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
  .\sunless.exe --steps 0 --allow console.write run examples\engine3d\SanctumTerrain.sun
  .\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\azarisz.sun
• Bal felső origó, jobbra nő x, lefelé y. RGB = 65536×R + 256×G + B. Pozitív méretek. A G.Rect kitöltött téglalap. A D.Circle kitöltött kört rajzol a középpont és a sugár alapján. A 0 sugarú kör egy pixel, negatív sugár hibás. A D.Line egy pixel széles vonal mindkét végponttal. Mindkét művelet a látható területre vág, kamera nélkül is.
• A run cam:Unit := (D.Camera [x y] [] []) a nézet bal felső világpontját állítja. A G.Rect, D.Circle, D.Line, D.Sprite, D.Region és D.Tilemap követi. Az első kamerahívás előtt a téglalap és a sprite férjen a képbe. A D.HudRect és D.Label mindig képernyő-koordinátákat használ. A felirat Text változó a read csoportban.
• D.Region a forrás sx, sy, sw, sh részét méretezi a célra. D.Tilemap esetén az ids sorfolytonos, cols×rows bájt, az első csempe 0. tw, th a forrás, dw, dh a célcsempe mérete.

FÁJLOK ÉS HANG
use std.fs as Fs
use std.bytes as B
pub proc ReadAll in [path:Text limit:U64] read [] edit [] fx [fs.read] out Result<Bytes,IoError>
pub op Slice in [offset:U64 count:U64] read [buffer:Bytes] edit [] fx [] out Option<Bytes>
• Fájlokhoz a Main legyen fx [fs.read console.write] out Result<Unit,IoError>. A try továbbadja az Err ágat. Siker esetén a záró kifejezés legyen give (tag Result<Unit,IoError> Ok unit). A korai kilépéseket is ehhez igazítsd. Adj a run elé --allow-read examples\engine2d kapcsolót. A vendégút relatív, / elválasztóval, .. nélkül. Korlát 8 MiB.
• try data:Bytes := (Fs.ReadAll ["data/ship.slas" 1052] [] [])
  A minta SLAS v1 fájl 1052 bájt, 28 bájt fejléc után 16×16 RGBA8 képpont. Ellenőrizd a fájlhosszt, az SLAS és RGBA jelölést, a verziót, a szélességet és a magasságot. A (B.Slice 28 1024 data) Some ágából kapott pixels a nyers puffer. None esetén adj hibát. A sikeresen kibontott képet így rajzold ki.
  run ship:Unit := (D.Sprite [40 80 64 64 16 16] [pixels] [])
• A MIDI-, PCM WAV- és Ogg Vorbis-fájlokat egyszer töltsd be a ciklus előtt. Slot 0–7, hangerő 0–100. A Load és Loop Bool eredményét ellenőrizd.
  try song:Bytes := (Fs.ReadAll ["audio/ember_vale.mid" 8388608] [] [])
  run loaded:Bool := (A.Load [0] [song] [])
  run playing:Bool := (A.Loop [0] [] [])
  Az egyszeri effektet egy már betöltött 1-es slotból indítsd.
  run hit:Bool := (A.Play [1 80] [] [])
  Az M.Tone fájl nélkül működik, 40–4000 Hz, 1–1000 ms. M gombra a MusicVolume és SfxVolume értékeivel válts a következő sorrendben. Mindkettő → csak effektek → csend → csak zene → mindkettő.

TELJES KIINDULÓ JÁTÉK | Game.sun
Öt csillagot kell elkapni. Space indít, bal és jobb nyíl mozgat, P szünetet kapcsol, R újrakezd, Esc kilép. A csillag közepe legyen az ütő szélességén belül, amikor az alja eléri az ütőt.

```sun
module Game
use std.console.gfx as G
use std.console.draw as D
use std.console.media as M

record Drop [x:I32 y:I32] end

op Fall in [d:Drop dt:I32 points:I32] read [] edit [] fx [] out Drop
  let speed:I32 := (add 145 (mul 28 points))
  give (with d [y := (add (get d y) (mul speed dt))])
end

pub proc Main in [] read [] edit [] fx [console.write] out I32
  do
    # 0 title, 1 playing, 2 paused, 3 lost, 4 won
    var mode:I32 := 0
    var px:I32 := 256000
    var star:Drop := (make Drop [x := 300 y := 58000])
    var score:I32 := 0
    var wasP:Bool := false
    var wasR:Bool := false
    while true do
      run ms:I32 := (G.Frame [] [] [])
      when (eq ms 0) do return 0 end
      run esc:Bool := (G.Down [27] [] [])
      when esc do return 0 end
      run start:Bool := (G.Down [32] [] [])
      run pause:Bool := (G.Down [80] [] [])
      run reset:Bool := (G.Down [82] [] [])
      run left:Bool := (G.Down [37] [] [])
      run right:Bool := (G.Down [39] [] [])
      when (and pause (not wasP)) do
        set mode := (if (eq mode 1) 2 (if (eq mode 2) 1 mode))
      end
      when (or (and start (eq mode 0)) (and reset (not wasR))) do
        set mode := 1
        set score := 0
        set px := 256000
        set star := (make Drop [x := 300 y := 58000])
      end
      set wasP := pause
      set wasR := reset
      when (eq mode 1) do
        let dt:I32 := (min 50 ms)
        let dx:I32 := (sub (if right 390 0) (if left 390 0))
        set px := (max 0 (min 512000 (add px (mul dx dt))))
        set star := (Fall star dt score)
        when (ge (get star y) 342000) do
          let offset:I32 := (sub (get star x) (div px 1000))
          when (or (lt offset 0) (gt offset 88)) do set mode := 3 else
            set score := (add score 1)
            run bell:Bool := (M.Tone [(add 440 (mul 90 score)) 90] [] [])
            set star := (make Drop [x := (add 48 (rem (add (get star x) 173) 504)) y := 58000])
            when (eq score 5) do set mode := 4 end
          end
        end
      end
      run sky:Unit := (G.Rect [0 0 600 400 529436] [] [])
      run rim:Unit := (D.Line [0 39 599 39 2834521] [] [])
      let x:I32 := (get star x)
      let y:I32 := (div (get star y) 1000)
      run trail:Unit := (D.Line [(sub x 6) (sub y 17) x y 11955018] [] [])
      run ball:Unit := (D.Circle [x y 8 16766032] [] [])
      run shine:Unit := (D.Circle [(sub x 2) (sub y 3) 2 16775899] [] [])
      run pad:Unit := (G.Rect [(div px 1000) 350 88 10 5037265] [] [])
      let count:Text := (if (eq score 0) "0" (if (eq score 1) "1" (if (eq score 2) "2" (if (eq score 3) "3" (if (eq score 4) "4" "5")))))
      let keys:Text := " / 5     LEFT  RIGHT      P PAUSE      R RESET      ESC EXIT"
      run points:Unit := (D.Label [18 11 16766032] [count] [])
      run help:Unit := (D.Label [30 11 12641279] [keys] [])
      when (ne mode 1) do
        let title:Text := (if (eq mode 0) "STAR WELL  /  SPACE" (if (eq mode 2) "PAUSED  /  P" (if (eq mode 3) "MISSED  /  R" "YOU WIN  /  R")))
        run panel:Unit := (G.Rect [180 167 240 60 1586241] [] [])
        run heading:Unit := (D.Label [216 188 16766032] [title] [])
      end
    end
  give 0
end
```

ELLENŐRZÉS ÉS INDÍTÁS A CSOMAG GYÖKERÉBŐL
.\sunless.exe check Game.sun
.\sunless.exe --steps 0 --allow console.write run Game.sun

Hiba esetén kérd az error/log_YYYY-MM-DD.log legutóbbi JSON-sorát. PowerShellben így olvasható ki.
Get-Content -Encoding UTF8 ".\error\log_$(Get-Date -Format yyyy-MM-dd).log" -Tail 1
A felhasználó megosztás előtt törölje a titkokat és személyes útvonalakat az argv mezőből és a többi mezőből is. A code, message, source, line, column, trace és hint alapján javítsd a kódot vagy a parancsot. Add vissza a javított teljes fájlt, és csak ténylegesen lefuttatott ellenőrzést nevezz sikeresnek.

JÁTÉKÖTLETEM
````
