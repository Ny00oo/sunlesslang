# Összetett karakterek

Import: use std.console.resources as R. Hatás: console.write. Az alkatrészek már definiált virtuális sprite-ok. Aszinkron betöltéskor előbb vedd át a képet.

    run actor:I32 := (R.Composite [64 64] [] [])
    run ok:Bool := (R.SetPart [actor 0 0 8 8 32 48 0 0 0] [body] [])
    run armed:Bool := (R.SetPart [actor 1 0 35 28 20 8 2 0 0] [weapon] [])
    run shown:Bool := (R.Sprite [actor 100 50 256 256] [] [])

A SetPart új hívással lecseréli az adott helyet. A 0–31 közötti helyek rétegszám, majd hely szerint növekvő sorrendben rajzolódnak. A forgatás 0, 90, 180 vagy 270 fok jobbra. A tükör 0–3, az első bit a bal és jobb, a második a felső és alsó oldal cseréje. Az x és y a vászonhoz viszonyított pozíció. Állóképnél a bal felső sarok, atlasznál a transzformált origó kerül ide.

A PartFrame a kiválasztott hely képkockáját cseréli. A RemovePart szabaddá teszi a helyet. A CompositePixel csatornái 0–3 között R, G, B, A. A teljes karaktert Release hívással engedd el.

`std.console.resources.Composite` · `std.console.resources.SetPart` · `std.console.resources.PartFrame` · `std.console.resources.RemovePart` · `std.console.resources.CompositePixel` · `std.console.resources.Sprite` · `std.console.resources.Release`
