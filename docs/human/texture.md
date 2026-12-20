# M4.10 · Nyers RGBA8 textúrák

Az [új modul](../../examples/resource/src/Texture.sun) a ResourceDemo része. A [minta](../../examples/resource/data/grid.slas) egy 3 × 2 pixeles, 42-es azonosítójú textúra. A kicsomagolt Sunless könyvtárban futtasd a parancsokat Linux x86-64 rendszeren, openat2 támogatással.

~~~sh
SL="$PWD/sunless"
cd examples/resource
file=$("$SL" build)
"$SL" verify "$file"
"$SL" --allow-read data run src/App.sun Sample grid.slas 1 1
"$SL" --allow-read data exec "$file" LoadTexture grid.slas
"$SL" --allow-read data exec "$file" Sample grid.slas 1 1
~~~

A LoadTexture azonosítót, szélességet, magasságot és saját pixelpuffert ad vissza az RGBA8 ágban. A Sample eredménye az (1, 1) pontban a következő.

~~~json
{"tag":"Ready","values":[{"r":16,"g":32,"b":48,"a":64}]}
~~~

A bal felső pixel koordinátája (0, 0). Az x jobbra, az y lefelé nő. Minden cella nyolc hexadecimális számjegye sorrendben a vörös, zöld, kék és alfa csatornát jelöli.

| y / x | 0 | 1 | 2 |
|---|---|---|---|
| 0 | FF0000FF | 00FF0080 | 0000FF00 |
| 1 | 01020304 | 10203040 | FFFFFFFF |

## Bináris elrendezés

Az [SLAS v1](../../spec/formats/slas-v1.json) 16 bájtos fejléce után az alábbi adatok következnek. A típuskód 2. A formátum kísérleti. A v1 a leírás verziója, a belső fejlécben nincs külön verziómező.

| Fájleltolás | Méret | Tartalom |
|---|---|---|
| 16 | 4 bájt | ASCII RGBA |
| 20 | 4 bájt | Szélesség, előjel nélküli U32, kis bájtsorrend |
| 24 | 4 bájt | Magasság, előjel nélküli U32, kis bájtsorrend |
| 28 | 4 × szélesség × magasság | Sorfolytonos RGBA8 pixelek, kitöltés nélkül |

Mindegyik csatorna 0–255 közötti egész. A színcsatornákat nem szorozzuk meg az alfával. Az átlátszó kék pixel kék értéke így 255 marad. A koordináták és a visszaadott csatornák Sunless-típusa U64. A fájlban egy csatorna egy bájt.

A teljes fájl mérethatára 1 MiB. A két fejléc után 262 137 pixel fér el. A Fits kizárja a nulla méreteket, majd ellenőrzi a szélesség ≤ 262137 div magasság feltételt. Csak ezután történik szorzás. A Pixel az eltolás kiszámítása előtt ellenőrzi a puffer pontos hosszát és mindkét koordinátát. A fájlon belüli bájtcím 28 + 4 × (y × szélesség + x).

## Élettartam és hibák

A szinkron App.Sample hívásonként újra betölti a fájlt. Több pixelhez használd a Texture.Load műveletet egyszer, majd a Ready és az RGBA8 ág kibontása után hívd többször a Texture.Pixel műveletet. A pixels paraméter csak olvasásra kölcsönzött Bytes. A [test_reuse teszt](../../tests/texture.py) teljes példát tartalmaz. A Texture.Sample elfogyasztja az átadott állapotot. A LoadTexture az Asset és a Texture szintjén is készít egy-egy Slice másolatot. Az M4.11 óta a Sample [bájtnézetekkel](views.md) kerüli el ezeket. Nincs GPU-feltöltés vagy gyorsítótár.

Az általános [betöltési hibák](loading.md) változatlanul továbbjutnak. Az SLAS által elfogadott 1-es és 3-as típus a textúrabetöltőben -10 kódot ad. A már külső szinten hibás 0-s típus eredménye -5. A Pending ágat a tiszta műveletek továbbadják.

| Failed kód | Feltétel |
|---|---|
| -10 | Az erőforrás típusa eltér a 2-estől |
| -11 | A belső fejléc rövidebb 12 bájtnál |
| -12 | Hibás RGBA jelölés |
| -13 | Nulla méret vagy túl sok pixel |
| -14 | Csonka vagy többlet pixeladat |
| -15 | A koordináta kívül esik a textúrán |

A CLI a Failed értéket JSON-ként is visszaadhatja sikeres kilépéssel. A hiányzó olvasási jogosultság ezzel szemben SL-F002 diagnosztikát és 5-ös kilépési kódot eredményez.

A [formátumleírás](../../spec/formats/rgba8-v1.json) és a [gépi interfész](../agent/texture.json) a tesztelt mintához tartozik. Az M4.10 Sunless-modulokkal bővíti a projektet. A nyelvi profil továbbra is M4.8, a bájtkód SLB4.
