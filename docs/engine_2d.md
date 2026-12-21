# Sunless Engine 2D · M8.1

A Windows x64 csomag gyökeréből indítható. A hosszabb interaktív futáshoz a példa megemeli a VM utasításkeretét.

~~~powershell
.\sunless.exe --steps 500000000 --allow console.write run examples\engine2d\Arena.sun
~~~

Az arany labda a két oldalfalról, a felső falról és az ütő tetejéről pattan vissza. A felső számláló találatonként egy ponttal nő. Ha a labda eléri a pálya alját, a játék megáll, és középen megjelenik az eredmény. Az **R** bármikor új kört indít nulla ponttal. A türkiz ütőt a nyilak vagy a WASD mozgatják, a Space gyorsít. Az Esc és az ablak bezárása befejezi a futást.

## Interfész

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
