# Modellek, képek és gyorsítótár

Import: use std.console.resources as R. A gazda birtokolja az azonosítókat. A pozitív azonosítót minden sikeres megszerzés után egyszer engedd el. A már elengedett azonosítóval ne rajzolj. A DrawMesh sorrendje modell, textúra, x, y, z. A textúra helyén 0 használható textúrázatlan modellhez.

A UsedBytes és a LimitBytes a motor erőforráskeretét mutatja. A CachedBytes az újrahasznosítható részt méri. A TrimCache az elengedett adatokat üríti. A VM teljes memóriáját külön mérd. Háttérbetöltéshez lásd a loading témát.

Példa: `examples/Streaming.sun`, `examples/ParallelRenderDemo.sun`.

SLS1 képekhez használj virtuális nevet (pl. lamp.sls). R.DefineSprite egyszer regisztrálja a képet, R.OpenSprite textúraazonosítót ad. Minden sikeres megnyitást zárj R.Release hívással. A név a VM végéig él. Példa: `examples/VirtualSprite.sun`.

SLS1 pixelgrafika: pal A #FF8800FF;template gem .A./AAA/.A.;layer 2 220;stamp gem 0 0 12 12 90 1
A row x y A.A egy pixelsort rajzol. A pont kihagyott képpont. A layer a rajzolási szintet és a parancsok alfáját állítja. A stamp a kivágott mintát tükrözi, jobbra forgatja, majd a legközelebbi képpont alapján méretezi.

Képkockákhoz lásd az atlas témát.

Hívások a katalógusból

`std.console.resources.DefineSprite` · `std.console.resources.OpenSprite` · `std.console.resources.DefineModel` · `std.console.resources.OpenModel` · `std.console.resources.Texture` · `std.console.resources.Mesh` · `std.console.resources.IndexedMesh` · `std.console.resources.Sprite` · `std.console.resources.DrawMesh` · `std.console.resources.DrawBatch` · `std.console.resources.BufferByte` · `std.console.resources.CachedBytes` · `std.console.resources.TrimCache` · `std.console.resources.UsedBytes` · `std.console.resources.LimitBytes` · `std.console.resources.Release`
