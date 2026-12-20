# M4.4 · Bináris fájlok olvasása

A Sunless könyvtárból indítva a következő példa csak a mellékelt data könyvtárat adja át a futtatónak. A standard kimenetre íráshoz külön engedély kell.

~~~sh
SL="$PWD/sunless"
cd examples/assets
"$SL" check --json
"$SL" project --json
"$SL" --allow-read data --allow console.write run
~~~

Az App.Main akkor írja ki az **Asset size OK** sort, ha a sample.bin pontosan nyolcbájtos. A sikeres kilépés 0, az olvasási vagy mérethiba 1, a sikertelen konzolírás 2. Ez a próba a méretet ellenőrzi. A teljes bájtsor megtekintéséhez az Assets.Load műveletet hívd meg.

~~~sh
"$SL" --allow-read data run src/Assets.sun Load sample.bin 8
"$SL" --allow-read data run src/Assets.sun Size sample.bin
"$SL" --allow-read data run src/Assets.sun Same sample.bin sample.bin
~~~

A három művelet sikeres eredménye sorrendben a következő.

~~~json
{"tag":"Ok","values":[{"hex":"534c00ff80000a01"}]}
{"tag":"Ok","values":[8]}
{"tag":"Ok","values":[true]}
~~~

Az exec és a fájlszintű run tesztparancs a Bytes értékeket hexadecimális alakban jeleníti meg. A programban a Bytes változatlan bináris adat. A nulla bájt és a nem UTF-8 adat megmarad. A byteLength és az eq kölcsönzi a bájtokat. A névvel ellátott Bytes érték tulajdonát a take művelet adja át.

## A beépített művelet

A std.fs.ReadAll bemenete path:Text és limit:U64. A read és edit lista üres, a szükséges hatás fs.read, az eredmény Result<Bytes,IoError>. A következő kód a példaprojekt Assets moduljának önállóan használható részlete.

~~~sunless
module Assets
use std.fs as Fs

pub proc Size
  in [path:Text] read [] edit [] fx [fs.read]
  out Result<U64,IoError>
  do
    try data:Bytes := (Fs.ReadAll [(take path) 1048576] [] [])
  give (tag Result<U64,IoError> Ok (byteLength data))
end
~~~

A try a hibaágat változatlanul továbbadja. Pontosan a megadott számú bájt megengedett. A nulla határ csak üres fájlra sikeres. A Size művelet 1 MiB-ot kér. A Linux adapter hívásonként legfeljebb 8 MiB adatot ad vissza akkor is, ha a hívó nagyobb korlátot ad meg. Ez a prototípus memóriakeretéhez választott korlát. A fájl növekedését a futtató a határon túl egy további bájt próbájával is ellenőrzi. Párhuzamos fájlmódosítás mellett a tartalomra nincs pillanatkép-garancia.

## Engedélyek és hibák

| Feltétel | Eredmény |
|---|---|
| A hívó fx listájából hiányzik az fs.read | SL-F001 a hívásnál |
| Nincs --allow-read kapcsoló a szükséges belépési ponton | SL-F002, indítás előtt 5-ös kód |
| A megadott gazdakönyvtár nem nyitható meg | SL-F002, 2-es kód |
| Abszolút út, üres, pont vagy dupla pont útvonalelem | Err, EACCES |
| Hiányzó fájl | Err, ENOENT |
| Szimbolikus link | Err, ELOOP |
| Könyvtár vagy névvel ellátott cső | Err, EINVAL |
| Túl nagy fájl | Err, EFBIG, részleges adat nélkül |

Az IoError.code a Linux hibakódja. Az alkalmazás a saját hibaágában dönt a visszatérésről. A fájlszintű tesztparancs sikeres VM-futáskor az Err értéket is kiírja.

Az engedélyezett gyökér a CLI indítási könyvtárához viszonyított. A projektfelderítés könyvtárváltása ezt nem módosítja. A megadott könyvtár legyen megbízható és csak a szükséges adatokat tartalmazza. A rendszer az openat2 Linux-hívással a gyökér alatt keres, tiltja a szimbolikus linkeket és a csatolási határok átlépését. Hiányzó vagy tiltott rendszerhíváskor az olvasás hibát ad. A fordításhoz Linux openat2 fejlécek szükségesek. A futtató nem nyújt általános folyamatelszigetelést.

## Mentett program

~~~sh
file=$("$SL" build)
"$SL" verify "$file"
"$SL" --allow-read data --allow console.write exec "$file" Main
~~~

A bájtkód a futtatandó programot tartalmazza. A könyvtárat és az engedélyeket minden indításkor meg kell adni. A sample.bin külön fájl marad, tartalma a források lenyomatát sem változtatja meg. A példa fájlt olvas, a kép-, modell- vagy hangformátumok dekódolása későbbi feladat.

Az M4.12 óta a ReadAll közvetlenül a VM pufferébe olvas. A [működés és mérés](direct-read.md) ismerteti a változó fájlokra vonatkozó szabályokat.

Az M4.13 [ReadRange művelete](ranges.md) egy megadott fájltartományt olvas be. A 8 MiB-os határ erre a blokkra vonatkozik.
