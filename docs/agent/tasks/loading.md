# Betöltés prioritással

SLS1 képekhez az R.DefineSpriteAsync [] [name source] [] jegyet ad.
Az R.OpenSpriteAsync ugyanarra a névre csatlakozhat. Az Activate vagy AwaitLoad
siker után textúraazonosítót ad, amit Release hívással kell lezárni.
`std.console.resources.DefineSpriteAsync` · `std.console.resources.OpenSpriteAsync`

Import: use std.console.resources as R. Hatás: fx [console.write]. Alaphelyzetben az aszinkron kérés induláskor munkát kap. Késleltetéshez előbb állíts be keretet.

    run configured:Bool := (R.StreamBudget [8388608 4 3] [] [])
    run ticket:I32 := (R.TextureAsync [w h] [pixels] [])

Ellenőrizd a configured értékét és a pozitív kérésazonosítót. Az előtöltést (R.Preload [ticket 200] [] []) indítja. Képkockánként egyszer hívd a StreamStep műveletet. A LoadProgress 0–99 folyamatban, 100 kész, -1 ismeretlen, -2 hibás. Kész kérésből Activate ad használható azonosítót. Az AwaitLoad blokkolhat. A félbehagyott kéréshez CancelLoad, az átvett erőforráshoz Release szükséges. A kérés és az erőforrás azonosítója eltér.

Példa: `examples/AsyncResourceDemo.sun`, `docs/roadmap/M19.8.md`.

Hívások a katalógusból

`std.console.resources.StreamBudget` · `std.console.resources.TextureAsync` · `std.console.resources.BufferAsync` · `std.console.resources.MeshAsync` · `std.console.resources.IndexedMeshAsync` · `std.console.resources.OpenModelAsync` · `std.console.resources.Preload` · `std.console.resources.StreamStep` · `std.console.resources.LoadProgress` · `std.console.resources.LoadStatus` · `std.console.resources.Activate` · `std.console.resources.AwaitLoad` · `std.console.resources.CancelLoad` · `std.console.resources.Release`
