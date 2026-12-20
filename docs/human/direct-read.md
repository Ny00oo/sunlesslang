# M4.12 · Közvetlen olvasás Bytes objektumba

A std.fs.ReadAll felülete és a mentett SLB4 program változatlan. Az új futtató a read rendszerhívás célterületeként egy még nem megosztott VM-objektum adatrészét adja át. Változatlan méretű fájlnál elmarad a teljes fájlméretű ideiglenes puffer és a belőle végzett másolás. Az operációs rendszer továbbra is átmásolja a bájtokat a felhasználói memóriába.

A kicsomagolt Sunless könyvtárban futtasd a következő parancsot.

~~~sh
SUNLESS_PROFILE=1 SUNLESS_AUDIT=1 ./sunless --allow-read examples/assets/data run examples/assets/src/Assets.sun Size sample.bin
~~~

A minta nyolc bájtos. A szabványos kimeneten az Ok ágban 8 jelenik meg. A számlálók a hibakimenetre kerülnek.

| Számláló | Mit mér |
|---|---|
| direct_bytes | A közvetlenül a VM-pufferbe beolvasott bájtok összege |
| probe_bytes | A méretellenőrző olvasások ténylegesen kapott bájtjai, a határon túli próbát is beleértve |
| file_resizes | Az első foglalás után sikeres növelések és zsugorítások száma |
| peak_bytes | Az egyszerre élő VM-objektumok legnagyobb összmérete |
| live_bytes | A VM-objektumok felszabadítása után megmaradt foglalás |

A számlálók az egész futásra vonatkoznak. A visszautasított olvasás közben már beérkezett bájtokat is számolják. A file_resizes a logikai átméretezéseket méri, a realloc belső mozgatásairól nem ad információt.

## Határok és élettartam

A [fájlhozzáférési szabályok](files.md) érvényesek. A tényleges felső korlát a hívó által megadott hossz és 8 MiB közül a kisebb. A ResourceDemo változatlanul 1 MiB-ot kér. A fájlpuffer a 32 MiB-os VM-keret része. A nézet csak a kész Bytes értékre nyitható.

A futtató először a megnyitott fájl leírójából kérdezi le a méretet. A rövid olvasásokat folytatja, a megszakított olvasást megismétli. Ha a terület megtelt, egyetlen bájtot próbál olvasni a verembe. Ha van további adat, a kereten belül legfeljebb 64 KiB-tal bővíti a még kizárólagosan birtokolt objektumot, majd eltárolja a próbabájtot. Ha közben rövidült a fájl, a ténylegesen beolvasott hosszra zsugorítja az objektumot. A változó fájl olvasása nem atomi pillanatfelvétel.

A határ átlépése EFBIG hibát ad. Sikertelen foglalásnál ENOMEM, olvasási hibánál az operációs rendszer hibakódja érkezik, amennyiben a hibaválasz elfér. A részleges Bytes felszabadul. Ha már a válasz objektuma sem fér el, a VM SL-R005 hibával áll le. A hívó részleges tartalmat egyik esetben sem kap.

## A mérés reprodukálása

A tools/bench_read.py egyetlen modult fordít a 0.4.10-es fordítóval, és ugyanazt a bájtkódot ellenőrzi és futtatja a 0.4.10 és 0.4.11 verziókkal. A régi futtató elérési útját argumentumként kell megadni. A következő példa a két szomszédos könyvtárba kicsomagolt kiadást feltételezi.

~~~sh
python3 tools/bench_read.py ../M4.11/Sunless/sunless
~~~

A bemenetek gyorsítótárazott fájlok. Méretenként és verziónként 3 bemelegítő és 31 mért futás szerepel, váltakozó sorrendben. A tools/measure_read.c kis Linux-folyamatból indítja a futtatót és wait4 segítségével méri a gyerekfolyamat maximális rezidens memóriáját. A medián idő tartalmazza a folyamatindítást, a modul betöltését, ellenőrzését, az olvasást és az eredmény kiírását. A program a beolvasott hossz visszaadásával elkerüli a nagy hexadecimális kimenetet. A [mérési napló](../bench-read.json) a nyers adatokat és a két futtató lenyomatát is tartalmazza.

## Az M4.12 kiadás mérése

| Fájl | Korábbi RSS-csúcs | Új RSS-csúcs | Korábbi idő | Új idő |
|---|---:|---:|---:|---:|
| 4 KiB | 3,5 MiB | 3,5 MiB | 3,2911 ms | 3,2523 ms |
| 1 MiB | 5,5 MiB | 4,5 MiB | 4,7365 ms | 4,4158 ms |
| 8 MiB | 19,5 MiB | 11,5 MiB | 12,5496 ms | 8,0631 ms |

A táblázat a folyamatonkénti csúcsok és idők mediánját mutatja. A 8 MiB-os mintán a medián idő 35,8%-kal rövidült. Kis bemenetnél az indítás költsége meghatározó, a kis különbségből nem érdemes általános következtetést levonni. Az idő és az RSS környezetfüggő. A VM saját peak_bytes számlálója a legnagyobb esetben mindkét változatnál 8 388 702 bájtot jelzett. A korábbi ideiglenes puffer nem tartozott a VM-objektumok közé, ezért a változás a teljes folyamat mérésében látható.
