# M4.14 · Részleges textúraolvasás

A [ResourceDemo](../../examples/resource/src/App.sun) három új művelete a fájl hosszát, a textúra fejlécét és egy választott pixelt ad vissza. A kicsomagolt Sunless könyvtárban Linux x86-64 rendszeren openat2 támogatással futtasd a parancsokat.

~~~sh
SL="$PWD/sunless"
cd examples/resource
file=$("$SL" build)
"$SL" verify "$file"
"$SL" --allow-read data exec "$file" FileSize grid.slas
"$SL" --allow-read data exec "$file" TextureInfo grid.slas
SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" SamplePartial grid.slas 1 1
~~~

| Hívás | Eredmény | Beolvasott adat |
|---|---|---:|
| FileSize | Ok, 52 bájt | 0 bájt |
| TextureInfo | Ready, azonosító 42, szélesség 3, magasság 2 | 28 bájt |
| SamplePartial | Ready, RGBA (16, 32, 48, 64) | 32 bájt |

A három külön parancs egyenként nyitja meg a fájlt. Egy SamplePartial híváson belül ugyanaz a megnyitott fájl szolgál a hossz, a fejléc és a pixel forrásaként. A fájl hosszához a rendszer a leíróhoz tartozó metaadatokat kérdezi le. A direct_bytes a rendszerhívásokon át kapott adatbájtokat számolja. A fizikai lemezforgalom és a fájlrendszer gyorsítótárának működése ettől eltérhet.

## A fájlolvasó használata

~~~sunless
module Preview
use std.file as F

pub proc Prefix
  in [path:Text] read [] edit [] fx [fs.read] out Result<Bytes,IoError>
  do
    try file:FileReader := (F.Open [(take path)] [] [])
    try total:U64 := (F.Size [] [file] [])
    try head:Bytes := (F.ReadAt [0 (min total 28)] [file] [])
  give (tag Result<Bytes,IoError> Ok (take head))
end
~~~

A FileReader saját tulajdonú, nem másolható érték. Továbbadásához take, a Size és a ReadAt hívásához rövid read kölcsönzés szükséges. A megnyitott fájl az utolsó VM-hivatkozás megszűnésekor záródik, a korai hibavisszatérés és a VM futási hibája esetén is. A folyamaton kívül nincs újra felhasználható fájlleíró. A CLI csak a típus nevét mutatja, az értéket nem fogadja parancssori bemenetként.

Az Open a [meglévő útvonalszabályokat](files.md) alkalmazza. A ReadAt a [ReadRange határait](ranges.md) követi, kérésenként legfeljebb 8 MiB-tal. Minden művelet fs.read hatást igényel. A Size és a ReadAt a megnyitáskori mérettel és módosítási idővel veti össze a fájl aktuális állapotát. A ReadAt az olvasás után is ellenőriz. Eltérés esetén az eredmény Err, az IoError kódja ESTALE. A részleges Bytes felszabadul.

Az útvonal lecserélésekor a megnyitott leíró az eredeti fájlra mutat. A következő Open az új fájlt nyitja meg. A méret és módosítási idő egyezése nem garantál változatlan tartalmat. Azonos méretű, azonos időbélyegű átírás észrevétlen maradhat. A rendszer nem zárolja a fájlt.

## Érvényességi szabályok

A [Partial modul](../../examples/resource/src/Partial.sun) a tényleges fájlhosszt adja át a Resource.CheckPrefix műveletnek. Az SLAS v1 külső fejléce 16, az RGBA8 belső fejléce 12 bájt. A rövid fájloknál csak a rendelkezésre álló bájtokat olvassa. Az ellenőrzések ugyanazokat a negatív hibakódokat használják, mint a [teljes textúrabetöltés](texture.md). A FileSize a rendszerhibákat Err értékként, a TextureInfo és SamplePartial pozitív Failed kódként adja tovább.

A részleges úton a rendelkezésre álló 32 bites SLAS adathossz legfeljebb 1 073 741 820 teljes RGBA8 pixelt enged meg a 12 bájtos belső fejléc mellett. A szélesség és magasság pozitív. Szorzás előtt a szélességet a pixelkorlát és a magasság egész hányadosával hasonlítjuk össze. A koordinátát a szélesség és magasság alapján ellenőrizzük. A bal felső pixel (0, 0), az x jobbra, az y lefelé nő. A pixel fájleltolása 28 + 4 × (y × szélesség + x).

A korábbi Sample és LoadTexture továbbra is 1 MiB-os teljes fájllal dolgozik. Sok pixel ismételt lekérdezéséhez a már betöltött puffer vagy egy megtartott FileReader célszerű. A SamplePartial egyedi lekérdezésre szolgál, a fejlécet minden új híváskor beolvassa. A [gépi interfész](../agent/partial.json) felsorolja a műveleteket és típusaikat.

## Mérési eredmények

A python3 tools/bench_partial.py parancs a Sunless gyökeréből futtatható. A program a jobb alsó pixel értékét ellenőrzi. Azonos bemeneten felváltva indítja a két eljárást, 3 bemelegítő és 31 mért futással, meleg fájlgyorsítótárral. A [mérési napló](../bench-partial.json) tartalmazza a futásonkénti időket és az összesített mérőszámokat.

| Fájlméret | Sample VM-csúcs | SamplePartial VM-csúcs | Sample medián | SamplePartial medián |
|---|---:|---:|---:|---:|
| 52 B | 348 B | 452 B | 4,270 ms | 4,562 ms |
| 262 172 B | 262 468 B | 452 B | 4,205 ms | 4,044 ms |
| 1 MiB | 1 048 872 B | 452 B | 4,529 ms | 4,508 ms |
| 4 GiB + 12 B | — | 452 B | — | 4,234 ms |

A legnagyobb eset ritka fájl, amelynek a fejlécét és az utolsó pixelét írtuk ki. A legutolsó pixel kezdőpozíciója 4 294 967 304. A SamplePartial mind a négy esetben 32 adatbájtot olvasott. A VM-csúcs az egyszerre élő objektumok méretét jelöli, a folyamat további memóriaigényét nem tartalmazza. A teljes időben benne van az indítás, az SLB4 ellenőrzése és az eredmény kiírása is. A kis mintán a részleges út nagyobb memóriát és több időt igényelt. Az 1 MiB-os esetben az idők közti kis különbségből nem érdemes általános gyorsulást feltételezni.
