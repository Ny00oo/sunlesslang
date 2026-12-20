# ByteView · M4.11

A ByteView egy meglévő bájtpuffer csak olvasható tartománya. A std.view.Open a Bytes egy részét, a Sub az aktuális nézet egy részét teszi elérhetővé. A VM csak a leírót foglalja le, az adatbájtokat a gyökérpufferből olvassa. A std.bytes.Slice saját másolatot készít, amelyet az eredeti puffer elengedése után is vissza lehet adni.

~~~sunless
module Preview
use std.view as V

pub op Magic
  in [] read [data:Bytes] edit [] fx [] out Option<U64>
  give (match (V.Open 0 4 data)
    [Some [header] (ReadMagic header)]
    [None [] (tag Option<U64> None)])
end

op ReadMagic
  in [] read [header:ByteView] edit [] fx [] out Option<U64>
  give (V.ReadU32BE 0 header)
end
~~~

A sikeres ágban a header kötést tovább lehet adni read paraméterként. Az ág lezárása után a data újra mozgatható. A None ágban nincs élő nézet. A fordító a Some ág végéig fenntartja a kölcsönzést, akkor is, ha a nézet utolsó használata korábbi.

## Műveletek

| Kifejezés | Eredmény |
|---|---|
| (V.Open start count data) | Option<ByteView> a Bytes tartományából |
| (V.Sub start count header) | Option<ByteView> a nézet tartományából |
| (V.At offset header) | Option<U64> egy bájtból |
| (V.ReadU32LE offset header) | Option<U64> négy bájtból, kis bájtsorrendben |
| (V.ReadU32BE offset header) | Option<U64> négy bájtból, nagy bájtsorrendben |
| (byteLength header) | A nézet hossza U64 típusban |

A kezdőpont és a hossz U64 típusú, bájtban megadott érték. A tartomány pontosan akkor érvényes, ha start ≤ hossz és count ≤ hossz − start. Az ellenőrzés kivonás előtt vizsgálja a kezdőpontot. A puffer végén nulla hosszú nézet megengedett. A túlnyúló olvasás None értéket ad akkor is, ha a gyökérpufferben egyébként lennének még bájtok. A résznézetek közvetlenül a gyökérpufferre mutatnak.

## Élettartam és korlátok

- Az Open és Sub hívást közvetlenül match vizsgálja. A Some ágban kapott nézetet csak az ágon belül használd.
- A ByteView kizárólag közvetlen read paramétertípusként írható ki. Lokális változóba, mezőbe vagy típusargumentumba nem tehető, és nem adható vissza.
- A nézeten és az aktív kölcsönzés forrásán a take tiltott. A hatókört megsértő használat SL-M004 hibát ad. Egy korábban elmozgatott pufferre az SL-M001 is vonatkozik.
- A VM a gyökérpufferre külön hivatkozást tart fenn. Az üres vagy kicsi nézet is életben tartja a teljes puffert az ág végéig.
- Az új bájtkódhoz legalább a 0.4.10 futtató szükséges. A régebbi modulokban használt Slice megmaradt.

## Pixelolvasás és mérés

A [Texture.SampleFile](../../examples/resource/src/Texture.sun) az SLAS fejléc ellenőrzése után megnyitja az adatrész nézetét. A ReadGrid ebből veszi a pixeladatok résznézetét. A SampleOwned a két saját tulajdonú szeletet készítő betöltést használja, majd a közös pixelolvasót hívja. Mindkét út ugyanabban az új modulban fut. Az önálló textúrát visszaadó LoadTexture működése megmaradt.

A kicsomagolt Sunless könyvtárban futtasd a mérést a python3 tools/bench_views.py paranccsal. A [mérési napló](../bench-views.json) bemenetenként és útvonalanként 3 bemelegítő és 31 mért futtatásból készült, felváltva cserélt sorrendben. A teszt minden alkalommal a jobb alsó pixel színét, a másolások mennyiségét és a felszabadításokat is ellenőrzi.

| Fájlméret | Útvonal | Slice által másolt bájt | VM csúcs bájtban | Medián idő |
|---:|---|---:|---:|---:|
| 52 | SampleOwned | 60 | 248 | 4,044 ms |
| 52 | Sample | 0 | 348 | 4,121 ms |
| 262 172 | SampleOwned | 524 300 | 524 488 | 3,981 ms |
| 262 172 | Sample | 0 | 262 468 | 3,852 ms |
| 1 048 576 | SampleOwned | 2 097 108 | 2 097 296 | 5,464 ms |
| 1 048 576 | Sample | 0 | 1 048 872 | 4,902 ms |

A SUNLESS_PROFILE=1 kapcsolóval a VM a szabványos hibakimenetre írja a peak_bytes, slice_bytes és views számlálókat. A csúcs az egyidejűleg élő VM-objektumok kért memóriája. A fájlolvasás ideiglenes puffere, a verem, a foglaló többlete és a folyamat többi része kívül esik rajta. A slice_bytes kizárólag a Slice által másolt adatok összege. Az időbe a folyamatindítás, a modul ellenőrzése, az I/O és a JSON kiírása is beleszámít. Az értékek környezetfüggők. A kis mintán a nézetek 100 bájttal növelték a mért csúcsot.
