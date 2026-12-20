# Fejlesztés

A 0.7.0 verziótól a `make` az önálló VM-et, a `make reference` a C referenciát építi. A `make selfhost` a kiadott driverrel ellenőrzi az önfordítást. A `make bootstrap` a C induló lépéstől a mintaprojektek futtatásáig végzi el a [fixpontpróbát](docs/M6.4b.md).

A Makefile gyökérből fut. A make clean && make test az alapellenőrzés, a make sanitize a cím- és nem definiált viselkedési hibákat vizsgálja GCC-vel. A make CC=clang tiszta építés után egy második fordítóhoz használható, ha telepítve van. A SUNLESS környezeti változó a teszt és az előnézet ellenőrzőjét választja ki, csak megbízható binárist adj meg.

A compiler/sun.h a belső interfész. A forrás és a tokenek egy CLI-futásig érvényesek. Az indexek 1-től indulnak a tok és tree tömbben, a nulla hiányzó kapcsolat. A source beolvas, a lexer tokent készít, a parser csak befejezett op deklarációt regisztrál. A resolve összegyűjti a névhibákat, a types ellenőrzi a kifejezéseket. Az ast és a diagnostics készíti a nyilvános kimenetet. A folyamatonkénti állapot nem újrahívható könyvtári API.

Nyelvi változáshoz mellékelj indoklást, pozitív és negatív próbát, a nyelvtan és a séma érintett változásait, valamint a korábbi kódra gyakorolt hatást. A build-termékeket ne verziózd. Módosítás előtt ellenőrizd a döntési naplót. A projekt Apache-2.0 licencű.

Az M2 belső interfésze a runtime/vm.h. Új utasításnál a bájtkódleírást, az emit, verify és vm modulokat, a típusellenőrzést és a pozitív, illetve hibás modulpróbát együtt aktualizáld. A csomaghoz generált SLB1 mintát friss példányból fordítsd. Az M1 parancsok kompatibilitását a tests/test.py, az M2 működését a tests/m2.py ellenőrzi.

M3 esetén a fordítási és tulajdonpróbák a tests/m3.py fájlban vannak. A runtime/values.h Value struktúrája skalárt vagy változatlan objektumhivatkozást tárol. A hold új belső hivatkozást kér, a drop egyet felszabadít, a replace a régi értéket elengedi és átveszi az újat. A MOVE a régi helyet érvényteleníti. A CLEAR a hatókör végi takarítást jelöli. Az SLB2 modulok előállításakor a compiler/lower.c az utasítások forrásfa-indexeit önálló leírókra cseréli. Új leíró esetén a runtime/descriptors.c típuskorlátait, a runtime/module.c olvasóját és íróját, valamint a runtime/verify.c vezérlésellenőrzését együtt módosítsd. A tests/slb2.py olvasója külön megvalósítás. Minden M3 futási próbához ellenőrizd az elmentett és a közvetlen kimenetet és a takarítás számlálóit is.

Az M4.1 modulbetöltő a compiler/modules.c fájlban tartja nyilván a tokenek forrását és a függőségi sorrendet. A projekt tesztjei a tests/modules.py fájlban vannak. Új diagnosztikánál ellenőrizd a hivatkozott fájl és a helyi bájthatárok helyességét is.

Az M4.2 CLI-belépést a tools/project/project.c kezeli. A tests/project.py ideiglenes könyvtárakban dolgozik, a projekt JSON-sémája a spec/api/graph.schema.json állományra is hivatkozik. A projekt tesztjéhez a jsonschema 4.18+ referencing függősége szükséges.

Az M4.3 tesztjei a tests/effects.py fájlban vannak. Új gazdahatásnál a fordító, a bájtkódellenőrző és a VM ellenőrzését, az engedély nélküli indítást és az I/O hibák kezelését együtt teszteld.

Az M4.4 tesztjei a tests/files.py fájlban vannak. Új fájlműveletnél ellenőrizd az engedély nélküli és a mérethatáron túli viselkedést, a forrás és az önálló bájtkód egyezését, valamint a korábbi fájlformátumokat.

Az M4.5 standard műveleteit a tests/bytes_ops.py ellenőrzi. Új bájtműveletnél frissítsd az utasításkódokat, a betöltési ellenőrzést és a docs/agent/bytes.json szerződést. A fejléc módosítása esetén ellenőrizd a spec/formats/slas-v1.json leírást és a független Python tesztkódolót is.

Az M4.6 generikus felületeit a tests/generics.py teszteli. Új megkötésnél a szimbolikus törzset hívás nélkül is vizsgáld. Ellenőrizd a konkrét hívást forrásból és mentett modulból, illetve a graph és describe adatait. A sablon és a konkrét kód típushelyei elkülönülnek.

Az M4.7 rekordtesztjei a tests/records.py fájlban vannak. Új típusnál ellenőrizd a szimbolikus és a konkrét mezőket, a modulazonosságot, a tulajdonátadást és az önálló bájtkódot. A gépi leírás mintáit az examples/records projekt graph kimenetével egyeztesd.

Az M4.8 típussablonjainak közös kódja a compiler/records.c fájlban található. A tests/variants.py a tests/records.py DataCase segédosztályát használja. Ágváltozás esetén vizsgáld a tag és match ellenőrzését, az összes ág tulajdonságait és a mentett kódot. A graph mintáját a StateDemo projektből frissítsd.

Az M4.9 tesztje a tests/loading.py. A két példaprojekt saját modulgyökérrel rendelkezik. A Loading.sun példányait tartsd azonosan. A tests/loading.py összeveti a két forrást, a docs/agent/loading.json műveleteit a describe kimenetével, a hibakódokat pedig a spec/formats/slas-v1.json sorrendjével.

Az M4.10 tests/texture.py tesztje a tests/loading.py LoaderCase osztályát használja. A grid.slas mintát a spec/formats/rgba8-v1.json mezői alapján ellenőrizd. Az általános SLAS-betöltő maradjon független a textúra belső formátumától. Minden új méretszámításnál a szorzás előtt igazold a felső határt.

Az M4.11 nézeteinél a compiler/ownership.c, a runtime/verify.c és a runtime/values.c ellenőrzéseit együtt teszteld. A tests/views.py a sérült modulok ellenőrző összegét újraszámolja. A tools/bench_views.py mindkét úton ellenőrzi a színt, a másolások mennyiségét és a VM foglalásainak felszabadítását. Az időmérést terheletlen környezetben, a tesztsor után futtasd.

Az M4.12 tesztjeihez a GNU ld --wrap lehetősége szükséges. A Makefile a tests/read_faults.c fájlt csak a tesztfuttatóba linkeli. A tests/direct_read.py a rövid olvasást, az eltérő méretjelentéseket és a hibás foglalásokat is ellenőrzi. Az időmérést a teljes tesztsor után, a tools/bench_read.py segítségével végezd. Az RSS és a VM-objektumok csúcsa eltérő mérőszám.

Az M4.13 tests/ranges.py tesztje a GNU ld --wrap=pread lehetőségével ellenőrzi az olvasási hibákat. A 4 GiB feletti eltolások tesztje ritka fájlt használ. A tools/bench_range.py futtatásához olyan ideiglenes könyvtárat válassz, amely támogatja ezt. A ReadAll és ReadRange megnyitási szabályait közösen tartsd karban, és figyelj a két különböző méretkorlátra.

Az M4.14 tests/partial.py tesztjei a tests/read_faults.c tesztváltozatban fájlcserét és módosítást idéznek elő egy elkülönített ideiglenes könyvtárban. A readers_opened és readers_closed számlálóknak futási hibánál is egyezniük kell. Az új típust és utasításokat a runtime/module.c és verify.c ellenőrzi.

## Pixelsorok

A ResourceDemo módosításakor ellenőrizd a tests/rows.py eseteit a make test és make sanitize célokkal. Az eljárások aláírásait a docs/agent/rows.json rögzíti. A méréshez kövesd a docs/human/rows.md lépéseit.

Az adaptív mintavétel szabályait a spec/api/adaptive.json írja le. Fordítás után a python3 tools/docs_adaptive.py frissíti a gépi leírást és a használati útmutató példatáblázatát. A python3 tools/bench_rows.py az M4.16-tól három stratégiát mér.

Az M4.17 pontozását a spec/api/balanced.json írja le. A tools/range_cost.py felsorolja a lehetséges felosztásokat. A tests/balanced.py ezzel ellenőrzi a Rows.sun közvetlen döntését. A python3 tools/docs_adaptive.py mindkét eljárás dokumentációját frissíti. A sorozatmérés a python3 tools/bench_balanced.py paranccsal ismételhető meg a make után.

## VM-profil

A spec/profile/v1.schema.json a gépi szerződés. A tests/profile.py rögzíti a számlálók jelentését a normál és hibás futásokon. A python3 tools/profile_rows.py ugyanabból a kilenc mérésből készíti a docs/agent/profile-rows.json és docs/human/profile-rows.md fájlokat. A bájtkód előállításának módosítása után ellenőrizd az utasításszámok változását.

## Programváltozatok összehasonlítása

A tools/compare.py Python 3.11 vagy újabb verziót és jsonschema csomagot igényel. A gépi szerződés a spec/profile/compare.schema.json fájlban található. A python3 tools/docs_compare.py a fordítás után újragenerálja a két mintajelentést és az emberi táblázatokat. Az eltéréseket ellenőrizd a tests/compare_profiles.py futtatása előtt. A megváltozott eredményt és a költségnövekedést külön kezeli az eszköz.

## Regressziós csomagok

A spec/profile/suite.schema.json és a spec/profile/regression.schema.json írja le a bemeneti és kimeneti szerződést. A tests/regress.py az esetsorrendet és a hibakezelést is ellenőrzi. A minták várt eredményeit a programtól függetlenül határozd meg. A python3 tools/docs_regress.py csak a mért eredményeket és az emberi összefoglalót generálja újra.

## Kimeneti diagnosztika

A tools/output_diff.py bájtindexet és kódpont szerinti oszlopot számol. A tests/diagnostics.py ellenőrzi a UTF-8 határokat, a kivonatok korlátozását és a v1 támogatását. A spec/profile/regression-v2.schema.json az alapértelmezett jelentés szerződése. A python3 tools/docs_diagnostics.py kizárólag a mellékelt szándékos elírásból generálja a nyilvános mintákat.

## Strukturált hívási lánc

A spec/profile/v2.schema.json és a spec/profile/regression-v3.schema.json a választható új formátumokat rögzíti. A tests/trace.py ellenőrzi a pontos helyeket és a szöveges és gépi hívási lánc egyezését. A python3 tools/docs_trace.py újrafuttatja a két célzott példát és frissíti a hozzájuk tartozó dokumentációt.

## Forrástérkép

A compiler/sourcemap.c a fordításkor használt pufferekből dolgozik. Az SLB író változtatása után ellenőrizd a tests/sourcemap.py eseteit. A docs/human/source-map.md parancsaival generálható a docs/agent/source-map.json és a docs/agent/locations.json. Az utóbbi szándékosan tartalmazza a nyilvános mintaprogram két sorát.

## M5 · Motorpróba

Az examples/engine/suite.json elvárásai a G1 példákból és az önálló állapotszámításból következnek. A tests/engine.py 48 egymásra épülő képkockát, a hibás lépés visszautasítását és a hívásszámokat is ellenőrzi. A python3 tools/docs_engine.py a funkcionális elvárások ellenőrzése után frissíti a két JSON-jelentést és az eredménytáblát.

## M5.1 · Entitástároló

Az examples/engine/entities.json rögzíti az életciklus elvárt eredményeit. A tests/entities.py ideiglenes tesztmodult készít a generációkimerülés és a hibás állapotátmenetek ellenőrzéséhez. Az EngineDemo forrásainak módosítása után ellenőrizd a korábbi elvárásokat is. A python3 tools/docs_engine.py és a python3 tools/docs_entities.py ugyanazon aktuális modulból frissíti a két dokumentációt.

## M5.2 · Komponensek

Az examples/engine/components.json önálló elvárásokat rögzít. A tests/components.py ideiglenes próbaprogramja a két hely minden jelenléti kombinációját és az elavult azonosítókat is ellenőrzi. Az EngineDemo módosításakor a korábbi két generátor mellett a python3 tools/docs_components.py parancsot is futtasd. Mindhárom jelentés ugyanarra a modulra vonatkozzon.

## M5.3 · Ütemezés

A Scheduler.Uses és a Components.Apply hozzáféréseit együtt módosítsd. A tests/scheduler.py független olvasási és írási halmazokat használ. A referencia mind a hat sorrendet megvizsgálja. A motor forrásának változásakor a közös modul lenyomata is változik. A projekt gyökeréből építsd újra a kilenc jelentést, majd futtasd a teszteket.

~~~sh
make
for d in engine entities components scheduler replay rollback chain rolling step; do python3 tools/docs_$d.py || exit 1; done
make test
~~~

## M5.4 · Visszajátszás

A tests/replay.py referenciafüggvénye a próbák pontosan ábrázolható időlépéseihez és a külön túlcsordulási esethez készült. Tetszőleges F32 számításnál a Python alapértelmezett pontossága eltérhet a VM működésétől. A replay.json elvárt eredményeit önálló számítással ellenőrizd. Az eltérést jelző próbákban a CompareReplay 1–3 közötti értéke várt eredmény lehet.

## M5.5 · Visszaállítás

A tests/rollback.py ellenőrzi a megőrzött lépéseket, az új ág eredményeit és az ütemező hívásszámát. A referencia összefűzi az eredeti és a módosított bemeneteket, majd az induló állapotból számolja újra az egész történetet. A közvetlen Restore próbája egy felszabadított első helyet és egy csak pozícióval rendelkező második entitást is használ. A sérült mentéses próbában a második jelenetet szándékosan az induló jelenetre cseréljük.

## M5.6 · Összekapcsolt felvételek

A tests/chain.py a tests/replay.py referenciafüggvényét hat egymást követő lépésre futtatja, a harmadik után is megtartva a számított állapotot. A két részre bontás csak az eredmények összevetésekor történik meg. A tesztmodul eltérő órával és eltérő generációval is készít önmagában érvényes második felvételt. Ezeket a CheckChain műveletnek már az összekapcsoláskor el kell utasítania.

## M5.7 · Gördülő előzménytár

A tests/rolling.py a teljes futásból választja ki a várt jelenetet, így az indexelés független a Rolling.Locate megvalósításától. A számlálóhatárt közvetlenül beállított U64 értékkel vizsgálja. A tools/docs_rolling.py a VM profiljából olvassa ki a méréseket. A memóriateszt azonos csúcsot vár 8, 16 és 32 bővítésnél, a konkrét bájtértéket a generált jelentés rögzíti.

## M5.8 · Képkockánkénti léptetés

A tests/step.py a teljes ablakot hasonlítja össze három Step és egy Push után. A tests/rolling.py sérült számlálójának egyik próbája 7 helyett 0-t használ, mert a 7 az első egyedi lépés érvényes végpontja. A teszt továbbra is ellenőrzi az 5-ös határesetet. A tools/docs_step.py a profilok mellett a két futási mód kimenetének bájtonkénti egyezését is ellenőrzi közös végpontoknál.

## M6 · A fordító fokozatos átállítása

Az [átvételi terv](docs/M6.md) minden fázisnál előírja a referencia és a Sunless megvalósítás összehasonlítását. Az M6.0 hibainjektálása kizárólag a próba-futtató része. A make test és az ASAN_OPTIONS=detect_leaks=0 make sanitize is tartalmazza a tests/bootstrap.py csomagot. Az utóbbi beállítás a LeakSanitizert kikapcsolja. A külön bájtpróba futtatása a python3 tools/check_bootstrap.py paranccsal lehetséges. Az írási tesztek saját átmeneti mappában dolgoznak. A standard modul módosítása után ellenőrizd a függő modulok lenyomatait és a tools/docs_regress.py jelentését.

## M6.1 · Lexer

A python3 tests/m6_lexer.py a make után önállóan is fut. A Makefile mindkét tesztsorban a megfelelő fordítási kapcsolókkal készíti a C referenciaadaptert. A compiler/lexer.c és a compiler/source.c a 0.6.0 rögzített referenciája. Az összehasonlítás előtt a tesztben tilos a pozíciók, diagnosztikák vagy lexémák utólagos korrigálása. A tools/docs_lexer.py csak azonos normál és sanitizeres jegyzőkönyv, teljes forráskorpusz és 1000 különböző generált bemenet esetén frissíti a jelentést.

## M6.2 · A parser karbantartása

A python3 tests/m6_parser.py ideiglenes C megfigyelővel hasonlítja össze a Sunless AST-t. A próba GCC vagy kompatibilis fordító cleanup támogatását és GNU ld wrap kapcsolóját igényli. A parser.c vagy modules.c átszervezésekor ellenőrizd a tests/parser_probe.py megfigyelési pontjait. A teljes mérés és az önálló bináris újraépítésének lépéseit a [jegyzőkönyv](docs/M6.2.md) és a [használati útmutató](docs/human/parser.md) tartalmazza.

## M6.3 · Szemantikai összevetés

A python3 tests/m6_check.py a C ellenőrzőből olvassa ki a referencia típusokat. A névtérhez és a generikus típusokhoz tartozó azonosítók értelmezését a [szemantikai útmutató](docs/human/semantic.md) rögzíti. A tests/semantic_cases.json a korábbi negatív forrásokat teszi önállóan újrafuttathatóvá. A változtatásokhoz tartsd meg a reprodukálható bemenetet. A referencia és az ellenőrző eredményeit ne módosítsd utólag.

A [mérés lépései](docs/M6.3.md) után a python3 tools/docs_check.py ellenőrzi az összesített eredményt és a csomagolt bináris egyezését. A tokenkeretek módosításakor futtasd a python3 tools/check_source_limits.py próbát is mindkét fordítással.
