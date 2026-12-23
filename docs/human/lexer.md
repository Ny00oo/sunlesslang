# M6.1 · A Sunless lexer használata

A [Lexer.sun](../../compiler_sun/Lexer.sun) a bemenetet Bytes értékként kapja, és csak a std.bytes ellenőrzött olvasási és szeletelési műveleteit használja. Az összes lexikai döntés Sunless kód. A [Driver.sun](../../compiler_sun/Driver.sun) végzi a fájlolvasást, egyedül ennek szükséges az fs.read hatás.

## Futtatás

A kicsomagolt Sunless könyvtárban futtasd a parancsokat. Az új fájlokhoz használj üres munkakönyvtárat.

~~~sh
make
mkdir -p .tmp
work=$(mktemp -d .tmp/lex.XXXXXX)
printf 'x := "é"\n' > "$work/input.sun"
./sunless build compiler_sun/Driver.sun "$work/lexer.slb"
./sunless verify "$work/lexer.slb"
./sunless --steps 500000000 --allow-read "$work" exec "$work/lexer.slb" Lex input.sun true
~~~

A csomagban szereplő compiler_sun/lexer.slb közvetlenül használható a fenti exec parancsban a frissen épített modul helyett.

A Lex első paramétere relatív fájlnév. A második true értéke a specifikáció 2. fejezetét, false értéke a 0.6.0 C referencia viselkedését választja. Az utóbbi a differenciális teszt célprofilja. A VM alapkerete egymillió utasítás maradt. Nagy forrásokhoz a `--steps N` kapcsolóval emelhető a [futtatási keret](profile.md), például `--steps 500000000`. A keret kimerülését SL-R003 jelzi.

## A kimenet értelmezése

Sikeres olvasáskor az Ok ág egyetlen Report rekordot tartalmaz. Ennek tokens mezője az eredeti sorrendben adja a tokeneket. A szöveg az eredeti UTF-8 bájtok másolata, a JSON text.hex mezőjében hexadecimálisan. A Python bytes.fromhex(token["text"]["hex"]).decode("utf-8") kifejezés visszaadja az eredeti szöveget az idézőjelekkel és az escape-ekkel együtt.

| kind | C név | Jelentés |
| ---: | --- | --- |
| 0 | End | Fájlvég, üres intervallum |
| 1 | Word | Név, kulcsszó vagy beépített név |
| 2 | Num | Egész literál, esetleges mínuszjellel |
| 3 | Sym | Írásjel, beleértve a := párt |
| 4 | Decimal | Tizedes literál |
| 5 | String | Idézőjeles szöveg |

A startByte nullától indul, az endByte már a token utáni első bájt sorszáma. A kezdeti BOM három bájtja beleszámít az eltolásba. A sor és az oszlop egytől indul, a CRLF egy sortörés. A fenti példában a specifikációs profil az alábbi értékeket adja.

| Token | kind | text.hex | startByte | endByte | line | column |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| x | 1 | 78 | 0 | 1 | 1 | 1 |
| := | 3 | 3a3d | 2 | 4 | 1 | 3 |
| "é" | 5 | 22c3a922 | 5 | 9 | 1 | 6 |
| EOF | 0 | | 10 | 10 | 2 | 1 |

A diagnostic mező None siker esetén. Hiba esetén Some tartalmazza az első hiba kódját, üzenetét, bájthatárait, sorát és oszlopát. A sikeresen felismert előtag megmarad, és nincs EOF token. A hibás UTF-8, a NUL, az önálló CR és a hibás literál SL-L001. A 32 768 rendes tokent meghaladó forrás SL-V001. A fájlolvasási hiba a külső Err ágban érkezik, ide tartozik az 1 MiB-ot meghaladó fájl is. Az Ok önmagában csak az olvasás sikerét mutatja.

## Két profil, változatlan referencia

| Eset | C-kompatibilis profil | Specifikációs profil |
| --- | --- | --- |
| Unicode escape, például \u{1F642} | SL-L001, Invalid escape | 1–6 hexadecimális számjegy és érvényes Unicode skalár esetén elfogadja |
| Többbájtos szöveg kezdőoszlopa | A C lexer a kezdőoszlopból levonja az UTF-8 többletbájtjait. Az eredmény akár negatív is lehet. | A nyitó idézőjel tényleges oszlopa |
| Nyers DEL és C1 vezérlőkarakter szövegben | Elfogadja | SL-L001 |

A kompatibilitási profil a referencia eredeti pozícióit is megőrzi. Az ellenőrző semmilyen eltérést nem javít ki a kimenet feldolgozásakor. A teljes fordítás továbbra is a C lexerrel indul, így a specifikációs profil új escape-jei még nem használhatók a C fordító bemenetében.

## Kapcsolódás a parserhez

A Begin inicializálja a Cursor értéket. A Next egyetlen másolható Span rekordot ad, és a következő tokenhez lépteti a kurzort. A hívó a már felismert rendes tokenek számát adja át, és End vagy negatív hibajelzés után megáll. A Scan ebből állítja össze a teljes jelentést. A parser a forrásbájtok megtartásával a Span indexeit is használhatja, így a szöveg másolása elhagyható.

## Reprodukálás

~~~sh
make test
ASAN_OPTIONS=detect_leaks=0 make sanitize
python3 tools/docs_lexer.py
~~~

A gyors külön próba a make után a python3 tests/m6_lexer.py paranccsal indítható. A [C adapter](../../tests/lexer_reference.c) közvetlenül a compiler/lexer.c és a compiler/source.c fájlokkal fordul. A Sunless végrehajtó kizárólag a saját bemeneti könyvtárát olvashatja. A [tesztprogram](../../tests/m6_lexer.py) a kimeneteket dekódolás előtt teljes bájtsorozatként hasonlítja össze, majd a lexémák bájtjait az eredeti fájllal is ellenőrzi.

Az első eltéréskor a .tmp/lexer-mismatch alatt megmarad a bemenet és a két nyers jelentés. A [gépi jegyzőkönyv](../agent/lexer.json) tartalmazza a generátor magját, a referencia és a Sunless modul azonosítóit, az egyes bemenetek és kimenetek SHA-256 lenyomatait és az eredményeket. A specifikációs próbák a kompatibilitási összehasonlításon felül futnak.
