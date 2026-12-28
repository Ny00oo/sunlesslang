# Sunless – architektúra és ellenőrzési jegyzőkönyv

[Ny00oo/sunlesslang, da8fffd](https://github.com/Ny00oo/sunlesslang/tree/da8fffde8b2aa9747d97194bee38cd17dc84db50c50694f443f079ec3495480f) · Windows x64 · M11.0

## Vezető megállapítás

A nyelv már saját fordítót és játékokat is kiszolgál. Az M11.1 tervezési kérdése az, hol váljon el a program végrehajtása a Windows eseménykezelésétől és a kép megjelenítésétől. A jelenlegi kód alapján először ezt a határt érdemes mérhetővé tenni. A teljes motor átírására nincs mérési indok.

A README az M11.0 nevet a Sunless Apps kiadásra használja. Az AGENTS.md ugyanezen a számon dokumentációs architektúra-felmérést javasol. A két tételt a kiadás nevének megtartásával, külön feladatként követném. A későbbi mérföldkövek tervek.

## Egy program útja

1. **Indítás.** A tools/launcher/sunlessapps_win.c a játékot külön parancssori futtatásra adja át. A futtatási paraméterek között szerepel a --steps 0, a console.write és a sunapps könyvtár olvasása. A cím és a leírás megjelenítési adat. Az indító a teljes mappára ad olvasást, ezért az ide helyezett játékok egymás fájljait is olvashatják. A futtatás megbízható programokra van méretezve.
2. **Csomagolás.** A tools/cli/cli_cmds.c és packer.c összegyűjti a belépési modult és függőségeit. A csomagoló a beágyazott standard könyvtárat is kezeli. Az SL-C001 ezen a határon keletkezhet. A hibafeltétel a forráscsomagolást és a fordítónak adott munkakönyvtár-hozzáférést együtt vizsgálja, így a kód önmagában nem azonosítja az okot.
3. **Fordítás.** A compiler_sun/Driver.sun Compile eljárása legfeljebb 1 MiB-os köteget kér az Fs.ReadAll művelettől. Ez külön korlát a fájlműveletek általános 8 MiB-os határa mellett. A lexer és a parser után a Graph.Bind köti össze a modulokat, a Resolve.Symbols és Index felépíti a neveket és deklarációkat, a Types.Analyze elemzi a programot. A Graph.Visit sorrendje és az újra bejárt tokenpozíciók segítik a kód és a forráspozíciók előállítását.
4. **Önfordítás.** A Windows CLI a compiler_sun/driver.slb fordítót erőforrásként tartalmazza. A compiler/ C referenciaimplementáció külön út. A Makefile selfhost célja újrafordítja a Driver.sun fájlt és bájtonként összehasonlítja az eredményt a tárolt fordítóval. A teszt azt jelzi, hogy a fordító reprodukálja saját kimenetét. A nyelvi szabályok helyességéhez külön pozitív és negatív tesztek kellenek.
5. **Végrehajtás.** A runtime/module.c, verify.c és vm.c a betöltés, az SLB4 ellenőrzése és a végrehajtás külön vizsgálati pontjai. A VM függvényenként számlálhatja a belépéseket és utasításokat. A natív rajzolás ideje ettől külön mérendő.

## A nyelv és a motor találkozása

A sunapps/StarCatcher.sun Fall művelete a Drop rekordból, az eltelt időből és a pontszámból új állapotot ad vissza. A Main kezeli a billentyűzetet és a képkockát, és console.write hatást deklarál. Ez jó teszthatár. A mozgás képernyő nélkül vizsgálható, az időzítés és a bemenet külön próbát igényel. A játék 50 ms-ra korlátozza az egy lépésbe beszámított időt, ezért hosszú képkockánál a mozgás lemaradhat a valós időtől. Ez a játék döntése.

Az in, read, edit és fx külön jelöli a bemenetet, az olvasási és módosítási hozzáférést, illetve a hatásokat. A take értékátadást jelöl tulajdonjog-átvitellel. Fordítói módosításnál a compiler_sun/Ownership.sun és a compiler/ownership.c viselkedését együtt kell tesztelni. A deklarált fs.read mellett a futtatónak is engedélyeznie kell a műveletet. Ezt helyben a Probe teszt igazolta.

### Különösen érzékeny változtatási pontok

| Terület | Konkrét megfigyelés | Ellenőrzés a következő módosításnál |
|---|---|---|
| Standard könyvtár | A packer.c a ListDir deklaráció szövegétől a modul végéig levágja a részt, ha nincs szükség a könyvtárlistázásra. A cél a régi SLB4 kimenet megőrzése. | Új fs eljárás hozzáadásakor legyen egy régi bájtos és egy új könyvtárolvasó minta. A C és Python csomagoló kimenetét is össze kell vetni. |
| VM állapot | A frames tömb és a profil statikus, az instruction_limit globális. A végrehajtási ciklus lépésszáma helyi változó. | Megszakítható futáshoz legyen teszt, amely több részletben és egyben ugyanazt az eredményt, hibapozíciót és teljes utasításszámot adja. |
| Windows-kapcsolat | A vm.c közvetlenül hív win_* függvényeket. A win_frame a QueryPerformanceCounter órát és a present műveletet is használja. | Elsőként az óra és a képkocka átadásának felületét különíteném el. Tesztben előre megadott időkkel lehessen ellenőrizni a kilépést és a képkockák sorrendjét. |
| Futtatási korlát | A nulla utasításlimit kikapcsolja a számlálóhoz kötött leállást. A natív hívások költsége változó. | Külön mérendő a VM-lépésszám, a natív hívások ideje és a megszakításig eltelt idő, különösen Frame nélküli ciklusban. |

## Grafika és hang

A runtime/raster3d.h felső mérethatára 600 × 400, legfeljebb 8 pontfénnyel. A raster_begin ellenőrzi a méreteket és a látószöget. A mélység az 1/Z értéket tárolja. A teljes double mélységi tömb törlése 1 920 000 bájt hívásonként, kisebb aktív felbontásnál is. Egy pontfény hat 128 × 128-as float árnyéktérképe további 393 216 bájt. Nyolc ilyen tömb összesen 3 MiB. Ezek számított adatmennyiségek, nem sebességmérések.

A runtime/winaudio.c 44,1 kHz-es, 441 mintás blokkokat és hat puffert definiál. Egy blokk névleges időtartama 10 ms. A tényleges késleltetést nem mértem. A dekódolt hang külön memóriában él, ezért a VM memóriahasználatán kívül a hangpuffereket is számolni kell.

**Javasolt mérés.** Ugyanazon a gépen rögzített kamerával és azonos jelenettel mérjünk 300 képkockát bemelegítés után. Külön sor legyen az üres kép, a textúrázott geometria, majd az 1 és 8 fény árnyékkal és anélkül. Rögzítsük a mediánt és a 95. percentilist ezredmásodpercben. A képkocka várakozását válasszuk el a tényleges rajzolástól. Kisebb felbontáson csak akkor érdemes a törlést szűkíteni, ha mérhető a nyereség és a felbontásváltási képteszt is átmegy.


## M11.0 felmérés lezárása

A fenti megfigyelések a da8fffd alapállapotot írják le. Az Apps kiadásszám változatlan. Az első konzolos próba után az elkülönített grafikus változat is lefordult helyben statikus libogg 1.3.5 és libvorbis 1.3.7 könyvtárral. A win-engine, win-names és a három Apps teszt átment. Ezek működési próbák, sebességadatot nem adnak.

| Határ | Az állapot gazdája | Átadás és fennmaradó függés |
|---|---|---|
| VM és host | runtime/vm.c, statikus frames és profile | A guest Frame hívása a win_frame belépési ponton jut a gazdához. Az utasításlimit a natív várakozás közben nem léptethető. |
| Idő és kép | runtime/winhost.c, QPC, időzítő, GDI ablak és DIB | A közös ütemezéshez monoton idő, várakozás, eseményfeldolgozás és képküldés kell. A GDI erőforrásait a Windows backend tartja életben. |
| Bemenet | winhost.c, ablaküzenetek és egérállapot | Bezáráskor ne legyen új kép. Az egérmintavétel a pumpálás után, a megjelenítés előtt maradjon. |
| Rajzolás | winhost.c és raster3d.c | A 2D GDI és a CPU-s 3D ugyanazt a DIB-et használja. A közvetlen írás előtt megmarad a GdiFlush, új képkockánál megszűnik az előző raszterelési cél. A régi GFX_SHOW út külön marad. |
| Fájlok és diagnosztika | runtime/files.c, tools/cli, runtime/diagnostic.c | A vendég fájljogai, a fordító munkaterülete és a gazda hibanaplója külön szabályrendszer. Az időzítés leválasztása ezeket nem érinti. |

## M11.1 első lépés – hordozható képkockakezelés

A runtime/frame.h és frame.c nem használ Windows-típusokat. A FrameHost egy háttérrendszerhez tartozó kontextust és négy visszahívást fogad. A FrameClock példányonként tartalmazza a frekvenciát, az előző bemutatás időpontját, a határidőt és az ezredmásodpercre váltás maradékát. Az óra nemnegatív, monoton számláló. A várakozás korábban is visszatérhet, ilyenkor az ütemező újra mér.

A FrameView kölcsönzött, felülről lefelé tárolt XRGB8888 képet jelöl. A sorlépés pixelben értendő. A gazda felel a memória méretéért és élettartamáért. A megjelenítő nem tarthatja meg a mutatót. A Windows a kijelölt DIB-et mutatja, új puffer és másolás nélkül.

A 60 Hz-es célhoz a korábbi egész hz/60 periódus marad. A rajzolás ideje beleszámít. Legalább egy periódusnyi késésnél a következő ütem az aktuális időből indul. Az eredmény pozitív ms, bezáráskor 0, hibánál −1. A blokk végén a hívó álljon le, ha az eredmény nem pozitív.

**Elfogadás.** A mingw32-make test-frame ablak nélkül vizsgálja a 16/17/17 ms mintát, korai ébredést, a 100 ms-os késést és az azt követő képet, az eseménysorrendet, a sorlépést, a bezárást, a hibákat és a határidő túlcsordulását. A win-engine és a tests/m10_0_terrain3d.py a valódi Windows-útvonalat ellenőrzi.

## M11.1 második lépés – írható 3D képfelület

A raster_begin először lezárja az előző rajzolást. Érvényes kamera esetén a FrameSource.acquire egyszer kér írható FrameSurface felületet. A Windows win_acquire_surface függvénye ellenőrzi az ablakot, majd GdiFlush után adja át a DIB címét. A korábbi GDI műveletek így a közvetlen írás előtt befejeződnek. A megjelenítéshez továbbra is csak olvasható FrameView tartozik.

A háttérrendszer tulajdona a memória. A felület felülről lefelé tárolt XRGB8888, a sorlépés pixelben értendő. A gazda legalább stride × height pixelnyi érvényes tárolót biztosít a raster_end hívásig. A raszterizáló ellenőrzi a címet, a méreteket, a sorlépést és a méretszorzatot. Az aktív terület legfeljebb 600 × 400. A mélységpuffer minden sikeres kezdéskor törlődik. Sikertelen lekérés, új képkocka, bezárás és erőforrás-felszabadítás után a korábbi célra nem lehet rajzolni.

A test-frame 8 × 8-as, aszimmetrikus próbaképe a régi 600 pixeles sorlépésű megvalósításból származik. A bal alsó 4 × 4 pixel értéke 0x747474, a többi fekete. Az új próba 11 pixeles sorokban a kitöltést is ellenőrzi, majd másik felületre vált. A Windows tereppróba az élő megjelenítést külön vizsgálja.

## M11.1 harmadik lépés – sprite-ok és csempetérképek

A runtime/raster2d.c a kamerához viszonyítja a célterületet, levágja a nem látható részt és a teljes célmérethez igazítja a mintavételt. Így a képszélen sem változik a nagyítás. A csempetérképnél csak a látható elemeket olvassa. Ha a terület teljesen kívül esik a képen, nincs szükség felületre vagy keverésre.

A Raster2D két műveletet kér a gazdától. A stage.acquire szinkronizálja és átadja az újrahasználható munkafelületet. A blend az elkészült téglalapot keveri a célképre. A jobb és alsó határ már kívül esik a téglalapon. A munkafelület mérete legalább a nézet mérete, a sorlépés pixelben értendő. Az adatok csak az adott hívás alatt írhatók. Sikertelen előkészítéskor nincs keverés. Az ideiglenes felület korábbi tartalmára nem lehet támaszkodni.

A bemenet RGBA bájtsorozat. A kimenet felülről lefelé tárolt 0xAARRGGBB, előre beszorzott színcsatornákkal. A 128-as átlátszósági értékű tiszta zöld így 0x80008000 lesz. A végső szín a háttértől is függ. Windowson a win_acquire_stage a GdiFlush után adja át a DIB-et, a composite pedig AlphaBlend hívást végez.

A test-frame ablak nélkül vizsgálja a kamera miatti kivágást, a tájolást, az átlátszóságot, a csempeazonosítókat és a hibás hozzáférést. A 3 pixel széles próbakép 5 pixeles sorokat használ. A két kitöltő pixel változatlan marad. A win-engine a tényleges Windows-keverés eredményét is ellenőrzi.

## M11.1 negyedik lépés – kitöltött téglalapok, körök és vonalak

A runtime/raster2d.c a ShapeTarget nézet méreteiből és kamerahelyzetéből számítja a látható képpontokat. Az első látható írás előtt egyszer kér írható XRGB8888 felületet. A mutatót csak az adott hívás alatt használja. A sorlépés pixelben értendő. A képen kívül maradó alakzat nem igényel hozzáférést. A Windows win_acquire_surface hívása a 3D rajzolással közös, és írás előtt GdiFlush műveletet végez. Ennek időigényét nem mértük.

A rögzített HUD téglalapja teljes egészében a képen belül legyen. A kamera aktiválása előtt a win_rect is ezt követi. A világkoordinátás téglalapból csak a látható rész kerül a képre. A kitöltött kör a határpontokat is tartalmazza. Nulla sugár esetén egy pontot rajzol. A vonal a hosszabb tengely mentén halad, mindkét végpontot tartalmazza, irányváltáskor azonos pixeleket érint. A vágás 64 bites koordinátákkal történik.

A GFX_CLS és a GFX_BOX ugyanazt a rögzített téglalaprajzolót használja. A képernyőn kívüli ablakszegélyek, a szöveg és a sprite-ok végső keverése továbbra is a Windows feladata.

A test-frame 9 × 7-es képen, 12 pixeles sorlépéssel ellenőrzi a rajzolást és a kitöltés épségét. A win-engine a Windows felületén is ellenőrzi a képpontokat. A tests/m7_gdi.py külön grafikus és konzolos változaton vizsgálja a régi parancsokat.

## M11.1 ötödik lépés – HUD-feliratok

A win_label a raster_label függvényt hívja. A hordozható rész ellenőrzi a kezdőpontot, az RGB-színt és a legfeljebb 8192 bájtos, érvényes UTF-8 szöveget. Üres szöveghez nem kér felületet. A kamera nem módosítja a felirat helyét. A TextProvider a rendelkezésre álló helyen belül 8 bites fedettségi maszkot ad vissza. A sorlépés bájtokban értendő. A nulla fedettség érintetlenül hagyja a hátteret, 255 esetén a megadott szín kerül a képre. A köztes értékeket a raster2d.c csatornánként keveri.

A runtime/wintext.c a Windows megvalósítás. DirectWrite formázza az UTF-16-ra alakított szöveget, és a három színcsatorna fedettségéből szürkeárnyalatos maszk készül. A 14 DIP méretű félkövér Segoe UI eltérhet a korábbi GDI rendszerbetűtől. Nincs automatikus sortörés. A mintapufferek legfeljebb 600 × 400 × 4 bájtot foglalnak összesen, egyetlen ablakkezelő szálon használhatók. A maszk a következő lekérésig érvényes. A Windows grafikus build a dwrite könyvtárral linkel.

A szöveg útvonalán nincs TextOutW. A közös DIB átadása továbbra is GdiFlush szinkronizálást használ. A sprite-ok végső keverése, az ablakkezelés és a képernyőre másolás a Windows feladata. Más rendszeren saját TextProvider szükséges.

A test-frame hibás és túl hosszú UTF-8 bemenetet, pontos mérethatárt, átlátszóságot, hibás maszkot és kameraeltolást vizsgál. A win-engine a magyar kettős ékezeteket, a képszélt és a Star Catcher súgóját is ellenőrzi.

## M11.1 hatodik lépés – saját 2D képkeverés

Ez a lépés felváltja a harmadik lépés köztes felületét és a korábbi AlphaBlend hívást. A sprite-ok, a csempék, a feliratok és az alakzatok közös Raster2D célleírót használnak. A forrás RGBA és a csempeazonosítók a hívás alatt változatlanok, a céltól elkülönülnek. A Windows a win_acquire_surface hívással, GdiFlush után adja át a képet. A 600 × 400 × 4 bájtos külön munkafelület és a hozzá tartozó eszközkörnyezet megszűnt. A 960 000 bájt a korábbi, igény szerint létrehozott képpuffer mérete. A teljes memóriahasználatot és a sebességet nem mértük.

A runtime/raster2d.c a látható képpontok színét közvetlenül az XRGB8888 célba írja. Nulla alfánál az egész eredeti szó megmarad. 255-nél a forrás RGB értéke kerül a képbe. A köztes értékeknél csatornánként, egész osztással számolunk.

    eredmény = (forrás × alfa + 127) / 255 + (háttér × (255 − alfa) + 127) / 255

A külön kerekítés az előre beszorzott forrás és a Windows által kevert háttér korábbi kerekítését követi. A cél felső bájtja nem színcsatorna. Az összes látható csempeazonosítót az első írás előtt ellenőrizzük. Ha a készlet legalább 256 elemes, minden bájtos azonosító érvényes.

A helyi összehasonlításhoz 256 darab 256 × 256-os képen végigjártuk egy csatorna minden forrás-, háttér- és alfaértékét, a többi csatornához eltolt vagy tükrözött értékeket használtunk. A Windows AlphaBlend és a raster_region 16 777 216 RGB kimenete megegyezett. Ez a próba külön segédprogrammal futott. Az állandó test-frame mind a 256 alfafokozatot, a kivágott csempéket, a sorvégi kitöltést és a hibás utolsó csempénél változatlan célképet ellenőrzi. A win-engine valós felületen pontos RGB-egyezést vár.

A grafikus buildnek nincs szüksége az msimg32 könyvtárra. A Windows-ablak, a felület szinkronizálása és képernyőre másolása, valamint a DirectWrite betűképek továbbra is platformfüggők.

## M11.1 hetedik lépés – ablak és események

A runtime/window.h és window.c ablakonként egy WindowState állapotot kezel. A szélesség és magasság a logikai rajzterületet jelöli, a többi állapot kezdetben nulla. A WindowHost az open, poll és destroy műveleteket biztosítja. A fullscreen és a capture opcionális. A hívások ugyanazon a szálon futnak, az operációs rendszer már megnyitás vagy módváltás közben is küldhet eseményt.

A window_open ismételt hívása élő ablaknál nem hoz létre új ablakot. A sikertelen megnyitás erőforrásait a háttérrendszer takarítja el. A window_closed lezárja a bemenetet, a window_destroy egyszer szabadítja fel a sikeresen megnyitott ablak erőforrásait. Bezárt példányt nem nyitunk újra. A Windows továbbra is egy ablakot használ.

A window_poll a rövid R és Esc leütések jelzését, valamint a relatív mozgást nullázza az új események fogadása előtt. A tartott billentyűk megmaradnak. Fókuszvesztéskor az összes bevitt állapot és az egérrögzítés törlődik. Mozgatás, átméretezés és sikeres teljesképernyős váltás után az előző egérpozíció érvénytelen. A window_view ugyanazzal az egész számú számítással adja meg a megjelenítés és az egérkoordináták képaránytartó téglalapját. A fekete sávokon nincs aktív egérgomb.

A runtime/winhost.c továbbra is Win32 üzeneteket fordít a közös függvényhívásokra. Az ablakstílus, a monitor kiválasztása, a kurzor fizikai mozgatása és a képernyőre másolás a Windows feladata. Más operációs rendszerhez külön háttérrendszer kell.

**Ellenőrzés.** A mingw32-make test-frame szimulálja a megnyitási hibát, a rövid leütést, a széles és magas ablakot, a fókuszvesztést rögzítés közben, a sikertelen módváltást és az ismételt bezárást. A win-engine.exe valós Windows-üzenetekkel vizsgálja a módváltást, az átméretezési értesítést és a bezárást. A win-engine.exe --pointer előtérben futó tesztablakot igényel. A 115-ös kilépés azt jelzi, hogy az egérrögzítés fizikai próbája nem futhatott le.
