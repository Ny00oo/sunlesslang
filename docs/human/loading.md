# M4.9 · Típusos erőforrás-betöltés

A [ResourceDemo](../../examples/resource/src/App.sun) fájlból olvas. Az SLAS v1 fejléc 16 bájtját ellenőrzi, és siker esetén a fájl azonosítóját, típuskódját és a teljes adatrészt adja át a hívónak. Az adatrész tetszőleges bájtsorozat. A képek dekódolása és a GPU-ra feltöltés külön lépés.

## Kipróbálás

Linux x86-64 rendszeren openat2 támogatás kell az olvasáshoz. A kicsomagolt Sunless könyvtárban futtasd a parancsokat.

~~~sh
SL="$PWD/sunless"
cd examples/resource
file=$("$SL" build)
"$SL" verify "$file"
"$SL" --allow-read data run src/App.sun Load sample.slas
"$SL" --allow-read data exec "$file" Load sample.slas
"$SL" --allow-read data exec "$file" ReadPayload sample.slas
"$SL" --allow-read data exec "$file" Load missing.slas
~~~

A két Load hívás ugyanazt az értéket adja a mintafájlból.

~~~json
{"tag":"Ready","values":[{"tag":"Blob","values":[16909060,1,{"hex":"534c00ff80000a01"}]}]}
~~~

A ReadPayload a nyolc adatbájtot adja vissza. A hexadecimális szöveg a CLI megjelenítési formája. A program belsejében a típus Bytes.

~~~json
{"tag":"Ready","values":[{"hex":"534c00ff80000a01"}]}
~~~

## Meghívás Sunlessből

Az [Asset modul](../../examples/resource/src/Asset.sun) a Resource.Inspect műveletet hívja. A Load egyetlen szinkron olvasás után Ready vagy Failed állapotot ad. A Payload tiszta művelet, amely egy már betöltött értéket fogyaszt el. A Pending ágat is átengedi, ha a hívó ilyen állapotot készít. A két külön CLI-parancs egyenként megnyitja a fájlt.

~~~sunless
module Consumer
use Asset as A
use Loading as L

pub proc Read
  in [path:Text] read [] edit [] fx [fs.read] out L.State<Bytes>
  do
    run state:L.State<A.Asset> := (A.Load [(take path)] [] [])
  give (A.Payload (take state))
end
~~~

A Blob egyágú variáns, így a match segítségével a nem másolható Bytes kivehető belőle. A dekóder a Slice művelettel önálló másolatot készít az adatrészről. A további lépések a take kifejezéssel átadják a tulajdonjogot. Ismételt átadáskor a fordító SL-M001 hibát ad.

## Hibák

A teljes fájl legfeljebb 1 048 576 bájtos lehet, ebből az adatrész legfeljebb 1 048 560 bájt. A nulla hosszúságú adatrész érvényes. A fejléc hibáit a táblázat sorrendjében vizsgáljuk. Az első hiba határozza meg az eredményt.

| Failed kód | Jelentés |
|---|---|
| -2 | A fejléc rövidebb 16 bájtnál |
| -3 | Eltérő SLAS azonosító |
| -4 | Ismeretlen verzió |
| -5 | A típuskód kívül esik az 1–3 tartományon |
| -6 | Nem nulla jelzőbitek |
| -7 | Nulla erőforrás-azonosító |
| -8 | A deklarált méret és az adatrész hossza eltér |
| pozitív | A Linux fájlhibakódja, például 2 hiányzó fájlnál vagy 27 a mérethatár túllépésekor |

Az engedélyezett gyökérhez képest relatív útvonalat adj meg. A futtató elutasítja a szimbolikus linkeket, a szülőkönyvtárba lépést és az abszolút útvonalakat. Ha hiányzik a --allow-read kapcsoló, a futtató SL-F002 diagnosztikával és 5-ös kilépési kóddal áll meg. Ekkor nincs Sunless-eredmény.

A Load és a ReadPayload csak fs.read engedélyt kér. A Main a korábbi konzolüzeneteket is kiírja, így a --allow console.write kapcsolót is igényli. Az alkalmazás visszatérési értéke siker esetén 0, fájlhibánál 1, formátumhibánál 2–8, konzolhibánál 9. A 10 a szinkron betöltő által jelenleg elő nem állított Pending érték számára fenntartott kód. A Load JSON-kimenetében a Failed érték szabályos függvényeredmény, ezért a CLI sikeresen befejeződhet hibás fájl esetén is.

## Gépi ellenőrzés

A [gépi szerződés](../agent/loading.json) a describe kimenetével és az [SLAS v1 leírással](../../spec/formats/slas-v1.json) együtt tesztelt. A grafikon a forrás gyökeréből a ./sunless graph examples/resource/src/App.sun paranccsal kérhető le. A check által kiírt M4.8 a generikus típusok nyelvi profilja. Az M4.9 ennek alkalmazása, a kiadási verzió a --version paranccsal olvasható ki.
