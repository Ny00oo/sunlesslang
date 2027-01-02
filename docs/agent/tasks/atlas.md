# Sprite-atlasz és animáció

Import: use std.console.resources as R. Hatás: console.write.

SLS1 atlasz: SLS1 8 8;loop 1;frame 100 4 8;pixel 1 1 #FFFFFFFF;frame 200 4 8;pixel 2 1 #FFFFFFFF
A FrameAt eltelt ezredmásodpercből számol indexet. A DrawFrame a képkocka origóját helyezi az adott pontra.

A fejléc egy képkocka méretét adja meg. A frame időtartama 1–60000 ms, utána a két origókoordináta következik. A loop 0 az utolsó képkockán áll meg, a loop 1 ismétel. Az időt a játék adja meg.

    run count:I32 := (R.FrameCount [] [name] [])
    run idx:I32 := (R.FrameAt [elapsedMs] [name] [])
    run ms:I32 := (R.FrameInfo [idx 0] [name] [])
    run shown:Bool := (R.DrawFrame [tex idx x y w h] [name] [])

A tex az OpenSprite eredménye. A FrameInfo mezői sorrendben 0–8 között az idő, origó X és Y, atlasz X és Y, szélesség, magasság, teljes idő és ismétlési jelző. A képkockaindex nullától indul. Hibás lekérdezésnél a FrameCount 0, a FrameAt és a FrameInfo −1 értéket ad.

`std.console.resources.FrameCount` · `std.console.resources.FrameAt` · `std.console.resources.FrameInfo` · `std.console.resources.DrawFrame`
