# Animációs idővonal

Import: use std.console.resources as R. Hatás: console.write. Az actor egy PlayState hívással elindított karakter.

SLA1 példa a bone sor után: sound 100 1;effect 100 5;hiton 120 0;hitoff 180 0

    run pending:I32 := (R.PendingEvents [actor] [] [])
    for i from 0 until pending do
      run kind:I32 := (R.NextEvent [actor] [] [])
      run cue:I32 := (R.LastEvent [actor 0] [] [])
    end
    run active:I32 := (R.HitActive [actor 0] [] [])

A NextEvent pontosan egy jelzést vesz ki. 0 üres, 1 event, 2 sound, 3 effect, 4 hiton, 5 hitoff. A LastEvent mezői 0–3 sorrendben azonosító, idő ms-ban, típus, eltelt ms. A HitActive a jelenlegi zónaállapotot adja. Az eseményeket állapotváltás előtt dolgozd fel. A hangot és a grafikát a játék indítja.

`std.console.resources.PendingEvents` · `std.console.resources.NextEvent` · `std.console.resources.LastEvent` · `std.console.resources.HitActive`
