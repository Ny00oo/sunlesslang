# Animáció és részecskék

Import: use std.console.motion as M. A (M.Step [steps] [tracks bursts] []) szinkron, két List<I32> bemenetet vár. Animációs hetes: időtartam, mód, fázis, szünet, képszám, kezdőérték, végérték. Kibocsátó: x, y, mód, mag, darabszám, élettartam, kor.

A Track mezői 0-tól: fázis, időpont, képindex, interpolált érték, eseményszám. A Burst mezői: kor, aktív darabszám, lejárat. A Spark mezői: x, y, korábbi x és y, sugár, fényerő. A gazda léptesse tovább a fázist és a kort. A Step -1 hibát jelez. Egy sikeres új köteg felülírja a régit. A Clear felszabadítja az eredményt.

`examples/ParallelMotion.sun` · `docs/roadmap/M19.14.md`

Hívások a katalógusból

`std.console.motion.Burst` · `std.console.motion.Clear` · `std.console.motion.Spark` · `std.console.motion.Step` · `std.console.motion.Track`
