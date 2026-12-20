# M6.0 · A fordító alapműveletei

A 0.6.0 kiadás a C17 induló fordítót és a VM-et bővíti. A két [Sunless példa](../../examples/bootstrap) az építendő fordító adatútját próbálja ki. A teljes lexer, parser, típusellenőrző és kódgenerátor a [következő lépcsők](../M6.md) feladata.

## Futó példa

A Sunless könyvtárból, Linux x86-64 rendszeren futtasd. A kimenethez használj új, privát mappát.

~~~sh
make
mkdir -p .tmp
work=$(mktemp -d .tmp/m6.XXXXXX)
mkdir "$work/in" "$work/out"
./sunless build examples/bootstrap/Tokens.sun "$work/in/tokens.slb"
./sunless --allow-read "$work/in" --allow-write "$work/out" run examples/bootstrap/Output.sun CopyFile tokens.slb copy.slb
cmp "$work/in/tokens.slb" "$work/out/copy.slb"
./sunless verify "$work/out/copy.slb"
./sunless exec "$work/out/copy.slb" ScanProbe 10000 9999
./sunless --allow-write "$work/out" run examples/bootstrap/Output.sun SavePair pair.bin 0 255
~~~

A CopyFile egy már lefordított SLB4 modult ír ki. A cmp siker esetén csendben marad, a verify eredménye OK SLB4. A ScanProbe mesterséges rekordokat hoz létre, és a 9999. indexen Some értékben 9999-es kind és offset mezőt ad vissza. A 10000. indexen None az eredmény. A SavePair a megadott számokból maga építi a két bájtot, a fájl tartalma hexadecimálisan 00 ff.

## Dinamikus tömbök

~~~sunless
var xs:List<U64> := (list<U64>)
set xs := (append (take xs) 83)
let count:U64 := (length xs)
let first:Option<U64> := (at xs 0)
let encoded:Option<Bytes> := (toBytes xs)
~~~

| Kifejezés | Szerződés |
| --- | --- |
| (list<T>) | Üres, tulajdonolt List<T>. A típusargumentum kötelező. |
| (append (take xs) elem) | Átveszi a listát és az elemet, a bővített lista az eredmény. A régi kötés csak új értékadás után használható. Nem másolható elemhez is take szükséges, ha kötésből jön. |
| (length xs) | Kölcsönzött olvasás, az elemszám U64. |
| (at xs index) | A nullától induló U64 indexhez Option<T> tartozik, ha T másolható. A hossz és a nagyobb indexek None értéket adnak. Negatív literál típushiba. |
| (toBytes xs) | List<U64> elemeiből Option<Bytes> készül. A 255 feletti értékeknél None az eredmény. Nincs csonkolás. |

A lista maga nem Copy. Tulajdonolt Text vagy belső lista hozzáfűzhető, de az at csak Copy elemet adhat ki. A fordító tokenjeihez érdemes a lexéma helyett pozíciót és hosszt tárolni egy Copy rekordban. Kölcsönzött ByteView nem lehet listaelem. A tároló üresen indul, az első elemnél négy helyet kap, majd geometrikusan nő a VM 32 MiB-os közös keretéig. A keret kimerülése SL-R005 hiba. A meglévő egymillió utasításos VM-keret is érvényes. A hosszú fordításokhoz e korlátokat az M6 során mérni kell.

## Fájlírás és hibák

~~~sunless
pub proc WriteAll
  in [path:Text data:Bytes] read [] edit [] fx [fs.write]
  out Result<Unit,IoError> host end
~~~

A host deklaráció kizárólag a beépített std.fs modulban érvényes. A hívó mindkét bemenet tulajdonát átadja, az eredményt kezeli vagy továbbadja. Használati példa az [Output.sun](../../examples/bootstrap/Output.sun).

| Eset | Eredmény |
| --- | --- |
| Hiányzó statikus hatás | SL-F001 a fordításkor |
| Hiányzó írási könyvtárjog | SL-F002 a belépés előtt, 5-ös kilépés |
| Hibás vagy ismételt gazdaopció | 2-es kilépés |
| Tiltott útvonal, létező cél vagy I/O hiba | Err, az IoError.code Linux errno értéket hordoz |
| Siker | Ok unit, a belépési pont JSON kimenetében null a Unit |

Az olvasási jog külön kapcsoló. A VM csak a kijelölt könyvtáron belül, meglévő alkönyvtárban hoz létre új fájlt. Egy írás legfeljebb 8 MiB. A meglévő név EEXIST hibát ad. Az üres, abszolút, pontot vagy dupla pontot önálló komponensként tartalmazó útvonal, az üres komponens, a fordított perjel, a kettőspont és az ASCII vezérlőkarakter tiltott. A szimbolikus link és a csatolási pont átlépése tiltott.

A rendszer a névtelen ideiglenes fájlba írt összes bájt és a sikeres fsync után egyetlen linkat művelettel teszi láthatóvá az eredményt. Nem támogatott fájlrendszeren hibát ad. A szülőkönyvtár áramkimaradás utáni tartósságára nincs garancia. A Linux követelményeket és a gazda feladatait a [biztonsági leírás](../../SECURITY.md) részletezi.

## Ellenőrzés

A [bootstrap.py](../../tests/bootstrap.py) a normál és sanitizeres tesztsor része. A hibainjektáláshoz a Makefile külön próba-futtatót fordít. Az önálló tesztet a make test után a python3 tests/bootstrap.py paranccsal lehet megismételni. Az [SLB4](../../spec/bytecode/slb4.md) leírja a típusokat, műveleti azonosítókat és a jogosultsági maszkot.

## Bájtszintű referencia-próba

A [check_bootstrap.py](../../tools/check_bootstrap.py) a C referenciával lefordít egy apró SLB4 modult. A tesztgenerátor a referencia bájtjait számkonstansokként adja egy Sunless programnak. A program List<U64> értékbe fűzi őket, majd toBytes és WriteAll segítségével készít el egy új fájlt. Futtatáskor az író csak az üres kimeneti mappához kap írásjogot. A teszt ellenőrzi a két fájl teljes bájtsorát, a VM ellenőrzőjét és hat egész bemenetre a futási eredményt.

A python3 tools/check_bootstrap.py önállóan is fut. A 0.5.8 referencia használatához első argumentumként a korábbi sunless futtatható fájl útvonalát kell megadni. A [mért eredmény](../agent/bootstrap.json) 306 egyező bájt. A próba a bájtok összeállítását és kiírását igazolja. Az utasítások kiválasztását és a modul hashének előállítását itt még a referencia végzi.
