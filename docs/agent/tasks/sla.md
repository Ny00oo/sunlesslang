# SLA1 animációk és események

Import: use std.console.resources as R. Hatás: console.write. Az actor egy Composite. A bind által hivatkozott helyekre előbb SetPart hívással tegyél képet.

    let name:Text := "wave.sla"
    let src:Text := "SLA1 800 1;bone 0 -1 16 16 0;bind 0 0 2 2;key 0 0 16 16 -30;key 0 400 16 16 30;event 400 7"
    run defined:Bool := (R.DefineAnimation [] [name src] [])
    run clip:I32 := (R.OpenAnimation [] [name] [])
    run pose:Bool := (R.ApplyAnimation [actor clip elapsed] [] [])
    run count:I32 := (R.EventCount [clip previous elapsed] [] [])

A fejléc két száma időtartam ms-ban és ismétlési jelző (0 vagy 1). A bone paraméterei index, szülő, x, y, fok. A key paraméterei csont, ms, x, y, fok. A bind hely, csont és két forgáspont-koordináta. Az event idő és azonosító.

A previous az előző, az elapsed az aktuális abszolút idő. Kezdetben previous = -1. Az EventInfo [clip previous elapsed index field] 0 mezője az azonosító, 1 az esemény abszolút ideje. Az AnimationInfo 0–5 mezője időtartam, ismétlés, csontok, kulcsok, kötések és események száma. A klipet zárd Release hívással.

`std.console.resources.DefineAnimation` · `std.console.resources.OpenAnimation` · `std.console.resources.ApplyAnimation` · `std.console.resources.AnimationInfo` · `std.console.resources.EventCount` · `std.console.resources.EventInfo`
