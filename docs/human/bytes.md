# M4.5 · Bájtok értelmezése Sunlessben

A std.bytes nyolc tiszta műveletet tartalmaz. A fájlolvasástól függetlenül, bármely Bytes kötésen használhatók. A puffer az utolsó argumentum, mert az in paramétereket követi a read csoport. Az eltolás nullától indul, minden hossz bájtban értendő.

| Művelet | Hívási példa | Sikeres érték |
|---|---|---|
| At | (B.At 4 data) | Egy bájt 0 és 255 között |
| Slice | (B.Slice 16 8 data) | A 16–23. indexű bájtok saját másolata |
| ReadU16LE, ReadU16BE | (B.ReadU16LE 6 data) | 2 bájtos egész |
| ReadU32LE, ReadU32BE | (B.ReadU32BE 12 data) | 4 bájtos egész |
| ReadU64LE, ReadU64BE | (B.ReadU64BE 0 data) | 8 bájtos egész |

Az LE a legkisebb, a BE a legnagyobb helyi értékű bájttal kezd. A 01 02 sorozat LE szerint 513, BE szerint 258. A számok előjel nélkül, U64 értékként érkeznek. A típus Option<U64>, a Slice esetén Option<Bytes>. Az eredmény Some, ha minden szükséges bájt elérhető. A None tartományhibát jelent. A puffer végén a nulla hosszú szelet érvényes, az At ugyanott már None. A szelet másolása időt és memóriát igényel, viszont a bemeneti puffer elengedése után is érvényes marad.

~~~sunless
module Preview
use std.bytes as B

pub op Version
  in [] read [data:Bytes] edit [] fx [] out Option<U64>
  give (B.At 4 data)
end
~~~

## Az SLAS v1 példa futtatása

A kicsomagolt Sunless könyvtárban futtasd a következő parancsokat.

~~~sh
SL="$PWD/sunless"
cd examples/resource
"$SL" check
"$SL" --allow-read data run src/Resource.sun Inspect sample.slas
"$SL" --allow-read data --allow console.write run
~~~

Az Inspect tesztparancs a következő adatot írja ki.

~~~json
{"tag":"Ok","values":[{"tag":"Valid","values":[16909060,1,{"hex":"534c00ff80000a01"}]}]}
~~~

Az Ok az olvasás sikerét jelzi. A Valid az ellenőrzött fejléc eredménye. A három érték az erőforrás azonosítója, a típuskód és a nyers tartalom. A fájltól független Decode műveletet a [Resource.sun](../../examples/resource/src/Resource.sun) tartalmazza. A példaprojekt 1 MiB-os korlátja a teljes fájlra vonatkozik. A 16 bájt hosszú fejlécet is bele kell számolni.

## A kísérleti fejléc

Az [SLAS v1 leírása](../../spec/formats/slas-v1.json) egy tesztformátum. A vegyes bájtsorrenddel ugyanazon fájlban ellenőrizhető a két olvasási irány. A típuskódokhoz még nincs véglegesített motorformátum. A példa megőrzi a nyers tartalmat, kép- vagy hangdekódolást nem végez.

| Eltolás | Hossz | Tartalom |
|---|---:|---|
| 0 | 4 | ASCII SLAS |
| 4 | 1 | Verzió, jelenleg 1 |
| 5 | 1 | Típuskód 1, 2 vagy 3 |
| 6 | 2 | Fenntartott jelzők, LE, értékük 0 |
| 8 | 4 | A fejléc utáni adat pontos hossza, LE |
| 12 | 4 | Nullánál nagyobb azonosító, BE |
| 16 | változó | Nyers bájtok, akár üresen |

A mintafájlban az azonosító 01 02 03 04, a nyolcbájtos tartalom hossza 08 00 00 00. Az ellenőrzés a csonka és a többletbájtokat tartalmazó fájlokat is elutasítja. Az azonos hosszú tartalom sérülését a formátum nem érzékeli, mert nincs benne ellenőrzőösszeg.

## A program visszatérési kódjai

| Kód | Jelentés |
|---:|---|
| 0 | Valid |
| 1 | Olvasási hiba, az Inspect eredménye Err(IoError) |
| 2 | ShortHeader, 16 bájtnál rövidebb adat |
| 3 | BadMagic, hibás SLAS azonosító |
| 4 | BadVersion |
| 5 | BadKind |
| 6 | BadFlags |
| 7 | BadId |
| 8 | BadLength |
| 9 | Konzolírási hiba |

A táblázat az App.Main értékeit adja meg. Ha a gazda még indítás előtt megtagadja az engedélyt, a futtató SL-F002 üzenettel és 5-ös kóddal tér vissza. A fájlnévvel indított exec a Main eredményét kiírja, a projekt run folyamatkódként adja vissza.

~~~sh
file=$("$SL" build)
"$SL" verify "$file"
"$SL" --allow-read data --allow console.write exec "$file" Main
~~~

Az új utasításokhoz a 0.4.4-es futtató szükséges. A korábbi SLB4 programokat ez a változat is kezeli.
