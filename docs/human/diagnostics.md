# A kimeneti eltérés helyének azonosítása

A Sunless gyökeréből a make után futtasd a szándékosan hibás példát. A parancs 1-es kilépési kódja a várt eredmény.

~~~sh
python3 tools/regress.py examples/diagnostics/suite.json examples/diagnostics/Typo.sun \
  --baseline examples/diagnostics/Reference.sun --console --show-diff
~~~

A [mintajelentésben](diagnostic-example.md) a color teszt két verziója csak egy ékezetes karakterben tér el. A tesztcsomagban rögzített elvárást a futtató külön hasonlítja össze mindkét változattal. A hely a szabványos kimenetben értendő. A generáló forrássort a jelentésből közvetlenül nem lehet meghatározni.

## A v2 jelentés feldolgozása

A cases lista id mezője azonosítja a tesztet. A candidate és a baseline külön tartalmazza a diagnostic mezőt. Az egyező megfigyelés diagnostic értéke null. A kimaradó vagy nem végrehajtható változat megfigyelése maga is null lehet. Esethiba esetén az error mezőt olvasd el.

| Mező a diagnostic objektumban | Értelmezés |
| --- | --- |
| stdout.byte_offset | Az első különböző bájt indexe nullától. Ha az egyik kimenet a másik előtagja, a rövidebb hosszával egyezik meg. |
| stdout.line, stdout.column | Egytől számított sor és Unicode-kódpont szerinti oszlop. Az LF új sort kezd. A tabulátor és a CR egy-egy kódpont. |
| stdout.expected_bytes, stdout.actual_bytes | A két teljes kimenet hossza bájtban. |
| stdout.kind | A shorter és longer a közös előtag utáni hiányt és többletet jelöli. A different más eltérést jelent. |
| stdout.excerpt | Alapból null. A --show-diff kapcsolóval az expected és actual mező legfeljebb 16 korábbi, az érintett és 16 következő kódpontot tartalmaz. |
| trap.expected, trap.actual | A várt és tényleges VM-hibakód. A null az adott oldalon hiányzó megszakítást jelöli. |

A stdout és a trap egymástól függetlenül lehet null. A részlet focus mezője a megjelenített szövegen belüli nullától számított kódpontindex. A rövidebb szövegnél a végére is mutathat. A left_clipped, expected_clipped és actual_clipped a kihagyott előzményt és a két kihagyott folytatást jelzi. A töredékes UTF-8 megjelenítésekor helyettesítő karakter szerepelhet. Az összehasonlítás mindig az eredeti bájtokon történik.

## Adatkezelés és kompatibilitás

A --show-diff kapcsoló a jelentésbe másolja a kimenet részleteit. Bizalmas bemenetnél hagyd el. A tesztleírás maga tartalmazza a várt szöveget. A diagnosztikai kapcsoló nem takarja el a fordító vagy a futtató külön hibajelzéseit.

A tesztcsomag formátuma továbbra is v1. A jelentés alapértelmezett [v2 sémája](../../spec/profile/regression-v2.schema.json) mellett a --report-version 1 visszaadja a [korábbi jelentést](../../spec/profile/regression.schema.json). A két kapcsoló együtt 2-es kódú használati hibát ad. A költségellenőrzés és a [kilépési kódok](regress.md) változatlanok.

Az M4.22 [strukturált hívási lánca](trace.md) a SUNLESS_PROFILE=json-v2 vagy a --report-version 3 beállítással kérhető.
