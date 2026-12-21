# Sunless Engine 2D · M8.2

A Windows x64 csomag gyökeréből indítható. A hosszabb interaktív futáshoz a példa megemeli a VM utasításkeretét.

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write run examples\engine2d\Arena.sun
~~~

Az arany labda a két oldalfalról, a felső falról és az ütő tetejéről pattan vissza. A felső számláló találatonként egy ponttal nő. Ha a labda eléri a pálya alját, a játék megáll, és középen megjelenik az eredmény. Az **R** bármikor új kört indít nulla ponttal. A türkiz ütőt a nyilak vagy a WASD mozgatják, a Space gyorsít. Az Esc és az ablak bezárása befejezi a futást.

## Sprite és felirat

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\SpriteDemo.sun
~~~

A [SpriteDemo](../examples/engine2d/SpriteDemo.sun) egyszer olvassa be a [ship.slas](../examples/engine2d/data/ship.slas) képet. A WASD mozgatja az űrhajót, a Space gyorsít, az Esc kilép. A felső sávban az aktuális állapot látható.

### Pontos szignatúrák

~~~sun
use std.console.draw as D

pub proc Sprite in [x:I32 y:I32 w:I32 h:I32 width:U64 height:U64] read [pixels:Bytes] edit [] fx [console.write] out Unit
pub proc Label in [x:I32 y:I32 rgb:I32] read [message:Text] edit [] fx [console.write] out Unit
~~~

A két deklaráció a beépített modul felületét írja le. A programba csak az importot másold. A rajzolás a GDI-s `sunless.exe` alatt működik. A műveletek a már megnyitott ablak háttérpufferét módosítják. Az eredmény a következő `G.Frame` híváskor látható.

~~~sun
proc Paint in [x:I32 y:I32 fast:Bool] read [ship:Bytes] edit [] fx [console.write] out Unit
  do
    let status:Text := (if fast "TURBÓ" "UTAZÁS")
    run icon:Unit := (D.Sprite [x y 64 64 16 16] [ship] [])
    run label:Unit := (D.Label [14 10 16777215] [status] [])
  give unit
end
~~~

- **Sprite** – Az első négy argumentum a cél bal felső sarka és mérete. A teljes téglalap férjen a 600 × 400-as képbe. A további két argumentum a forrás szélessége és magassága. Mind a négy méret pozitív. A kölcsönzött puffer pontosan `width × height × 4` bájt, legfeljebb 8 MiB. A sorok felülről lefelé, a pixelek balról jobbra követik egymást, kitöltés nélkül. Csatornasorrend R, G, B, A. Minden csatorna 0–255. Az alfát a gazda szorozza be a színcsatornákba.
- **Label** – Az x, y az ablakon belüli bal felső pont, az rgb a Rect színkódja. Egy sor UTF-8 szöveget fogad, legfeljebb 8192 bájtot. A háttér átlátszó, a szélen túlnyúló szöveg levágódik. Változó felirat előtt rajzold újra a hátteret.
- **SLAS v1** – A demó 16 × 16 pixeles fájlt vár. A 16 bájtos fejlécben a verzió 1, a típus 2, a jelzők nullák, az adatmező hossza 1036 bájt, az azonosító nem nulla. Az `RGBA` jelölést két 32 bites little-endian méret követi. A `B.Slice 28 1024 data` adja a nyers képet. Fájlbetöltéshez a `fs.read` hatás és a `--allow-read` könyvtárengedély is kell. A rajzolás önmagában nem igényel fájlhozzáférést.

## Ablak, bemenet és téglalap

Importáld a `use std.console.gfx as G` modult. Mindhárom művelet `proc`, a hívó hatása `fx [console.write]`. Minden bemeneti szám I32. A koordináták képpontok, az origó a bal felső sarok, Y lefelé nő.

| Hívás | Eredmény | Működés |
| --- | --- | --- |
| `run ms:I32 := (G.Frame [] [] [])` | I32 | Először 600 × 400-as ablakot nyit és sötét hátteret mutat. Utána az elkészült puffert jeleníti meg. Feldolgozza az üzeneteket és az eltelt ezredmásodperceket adja vissza. Bezáráskor 0. |
| `run held:Bool := (G.Down [37] [] [])` | Bool | A legutóbbi üzenetfeldolgozás szerinti állapot. Fókuszvesztéskor törlődik. Ismeretlen kódra false. |
| `run fill:Unit := (G.Rect [0 0 600 400 1120046] [] [])` | Unit | Kitöltött téglalapot rajzol a háttérpufferbe. A paraméterek sorrendje x, y, szélesség, magasság, RGB. |

A szín 0 és 16777215 közötti egész, értéke vörös × 65536 + zöld × 256 + kék. A méret legyen pozitív, a téglalap férjen a képre. Ablak nélküli rajzolás vagy hibás határ esetén a VM hibát jelez.

| Billentyű | Bal | Fel | Jobb | Le | W | A | S | D | Space | R | Esc |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Kód | 37 | 38 | 39 | 40 | 87 | 65 | 83 | 68 | 32 | 82 | 27 |

## Hurok

1. Hívd a Frame műveletet. Nulla esetén lépj ki. A QPC-alapú ütemezés célja 60 kép/s. A dt terheléskor megnőhet.
2. Olvasd a gombokat. A gyors R- és Esc-leütést a gazda egy képkockára megőrzi. Az Esc kezeléséről a program dönt.
3. Frissítsd az állapotot. Az Arena ezredképpontban tárolja a pozíciót, ezért a képpont/másodperc sebességet a dt ezredmásodperceivel szorozza. A fizika legfeljebb 100 ms-ot dolgoz fel lépésenként.
4. Rajzold meg a teljes hátteret és az objektumokat. A következő Frame egyetlen BitBlt művelettel mutatja meg a képet. Kilépéskor a gazda felszabadítja az erőforrásokat.

A [forrásban](../examples/engine2d/Arena.sun) a Smoke a pályahatárokat, a Rally az ütközést, a pontozást és az újraindítást teszteli ablak nélkül. A Timed 60 képkockán át kirajzolja a találatot, a végeredményt és az új kört, majd visszaadja az összidőt. Az új modul nem ír billentyűfájlt. A [Pulse](../demos/gdi/Pulse.sun) régi std.console.Write parancsai továbbra is használhatók külön hurokban. A GFX_CLS töröl, a GFX_COL színt választ, a GFX_BOX rácsmezőt rajzol, a GFX_SHOW megjelenít és 90 ms-ot vár.

## Arena · ütközési szabályok

A Play kiszámítja, mikor keresztezi a labda alsó éle az ütő tetejét. A vízszintes átfedést mindkét test ütközéskori helyzetével vizsgálja, ezredképpontban, mikroszekundumos időfelbontással. Csak lefelé mozgó labda szerez pontot. A visszaverődés a képkockából hátralévő időt is figyelembe veszi. Az ütő felső korlátja 48 képpont, hogy a labdának maradjon helye a visszapattanáshoz.

A Tick megőrzi a lezárt kör állapotát. Az R lenyomásának elején egyszer állítja vissza a kezdőpozíciókat és a pontszámot. További újraindításhoz engedd fel, majd nyomd le ismét.
