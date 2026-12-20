# M4.13 · Pontos fájltartományok

A std.fs.ReadRange a megadott fájl egy részét közvetlenül egy új Bytes objektumba olvassa. A hívás szinkron. A path tulajdonjoga átkerül a hívott eljáráshoz. Az offset a fájl elejétől, nullától számított bájtpozíció. A count a kért bájtok pontos száma. Mindkét szám U64.

~~~sunless
module Header
use std.fs as Fs

pub proc Read
  in [path:Text] read [] edit [] fx [fs.read] out Result<Bytes,IoError>
  do
    run block:Result<Bytes,IoError> := (Fs.ReadRange [(take path) 16 12] [] [])
  give (take block)
end
~~~

A hívó teljes blokkot vagy hibát kap. Az olvasás határa kérésenként 8 MiB. A teljes fájl ennél nagyobb is lehet. A ReadAll továbbra is a teljes fájlra alkalmazza a mérethatárt. Egy nulla hosszú kérés is megköveteli a könyvtárengedélyt és egy megnyitható, szabályos fájlt.

## Kipróbálás

A kicsomagolt Sunless könyvtárból Linux x86-64 rendszeren futtasd a parancsokat. Az [AssetProbe](../../examples/assets/src/App.sun) fordítása után a mentett modul több fájllal is használható.

~~~sh
SL="$PWD/sunless"
cd examples/assets
file=$("$SL" build)
"$SL" verify "$file"
"$SL" --allow-read data exec "$file" Range sample.bin 2 4
"$SL" --allow-read ../resource/data exec "$file" Range grid.slas 16 12
"$SL" --allow-read ../resource/data exec "$file" Range grid.slas 44 4
"$SL" --allow-read data exec "$file" RangeSize sample.bin 8 0
~~~

| Hívás | Eredmény az Ok ágban |
|---|---|
| sample.bin, 2-től 4 bájt | 00ff8000 |
| grid.slas, 16-tól 12 bájt | 524742410300000002000000, az RGBA jelölés és a 3 × 2 méret |
| grid.slas, 44-től 4 bájt | 10203040, az (1, 1) pixel |
| RangeSize a fájl végén, 0 bájt | 0 |

A Range nyers bájtokat ad vissza. A RangeSize ugyanezt az olvasást végzi el, és csak a kapott blokk hosszát írja ki. A mintában az eltolásokat a fájl ismert elrendezése alapján választottuk. A ReadRange önmagában nem ellenőrzi a formátumot. A teljes SLAS és RGBA8 ellenőrzéshez a [Texture modult](texture.md) használd.

## Hibák és határok

A [ReadAll útvonalszabályai](files.md) érvényesek. Az fs.read jogosultság hiánya SL-F002 diagnosztikával és 5-ös CLI-kóddal állítja meg a programot. Az engedélyezett gyökéren belül a megnyitás és a fájltípus vizsgálata megelőzi a tartomány ellenőrzését. Hiányzó fájlnál például ENOENT, könyvtárnál EINVAL az eredmény.

| Feltétel | Az Err ág IoError kódja |
|---|---|
| count nagyobb 8 388 608-nál | EFBIG |
| offset nagyobb 9 223 372 036 854 775 807-nél | EOVERFLOW |
| offset a fájlvég után van, vagy a kérés túlnyúlik a fájlon | ERANGE |
| A fájl a kért blokk kiolvasása előtt véget ér | ERANGE |
| A VM nem tudja lefoglalni a puffert | ENOMEM, ha a hibaválasz elfér |

A sorrend a táblázat szerinti. A futtató először összeveti az offset értéket a fájlmérettel, utána a count értéket a különbséggel. Az összeadás csak az ellenőrzés után történik. Az offset és a fájlhossz egyenlősége pontosan nulla hosszú kérésnél érvényes.

A pread részleges eredménye esetén az olvasás az első hiányzó bájttól folytatódik. EINTR esetén a futtató megismétli a hívást. Ha nem jön meg a teljes blokk, a VM felszabadítja a félkész értéket. A változó fájl adatairól nincs atomi pillanatfelvétel. Minden hívás külön nyitja meg a fájlt, így két kérés között a tartalom megváltozhat.

## Mérés

A python3 tools/bench_range.py parancs a Sunless könyvtárból futtatható. A program az utolsó 4096 bájt utolsó négy bájtját értelmezi nagy bájtsorrendű számként. A Range csak a blokkot olvassa be, a Whole a teljes fájl végére nyit ByteView nézetet. Mindkét út ellenőrzi a kapott számot és a VM foglalásainak felszabadítását. A legnagyobb minta ritka fájl, amelynek csak az utolsó blokkját írtuk ki. A Whole ott túllépné a ReadAll korlátját.

| Fájlméret | Range VM-csúcs | Whole VM-csúcs | Range idő | Whole idő |
|---|---:|---:|---:|---:|
| 4 KiB | 4 232 B | 4 232 B | 3,641 ms | 3,423 ms |
| 1 MiB | 4 232 B | 1 048 712 B | 3,405 ms | 3,716 ms |
| 8 MiB | 4 232 B | 8 388 744 B | 3,988 ms | 8,810 ms |
| 4 GiB + 4 KiB | 4 232 B | — | 4,145 ms | — |

A VM-csúcs az egyszerre élő objektumok méretét mutatja. A teljes Linux-folyamat medián RSS-csúcsa a 8 MiB-os példán 3840 KiB volt a Range és 12 032 KiB a Whole esetén. A direct_bytes a rendszerhívásokon keresztül beérkezett adatok mennyiségét jelzi. Ebből a fizikai lemezforgalom nem határozható meg.

A [mérési napló](../bench-range.json) 3 bemelegítő és 31 mért futást tartalmaz bemenetenként és útvonalanként. Az időadatok mediánok, meleg fájlgyorsítótárral. A folyamatindítás, a modul betöltése és ellenőrzése, az olvasás és az eredmény kiírása is része az időnek. Az eredmény környezetfüggő. A 4 KiB-os fájlon a teljes beolvasás valamivel gyorsabb volt.
