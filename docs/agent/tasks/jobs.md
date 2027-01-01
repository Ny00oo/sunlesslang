# Elkülönített feladatok egyetlen .sun fájlból

Import: use std.console.parallel as P. Hatás: fx [console.write]. A Job egy névvel megadott, tiszta I32 → I32 eljárást ellenőriz, az általa hívott kódot is beleértve.

    let name:Text := "Sum"
    run job:I32 := (P.Job [] [name] [])
    when (eq job 0) do return 1 end
    run ticket:I32 := (P.Async [job 10 2000] [] [])
    when (eq ticket 0) do return 2 end
    run resultCode:I32 := (P.Await [ticket 0] [] [])
    run state:I32 := (P.Status [ticket 0] [] [])
    run freed:Bool := (P.Release [ticket] [] [])

Listához használd a (P.Parallel [job 2000] [inputs] []) hívást. Legfeljebb 32 egyidejű elem, elemenként 1–1 000 000 utasítás, indításonként legfeljebb 16 millió. A keretet előre foglalja a VM. A Status 0 függő, 1 siker, negatív hiba. Az Await blokkol, és a nulla érvényes eredmény is lehet. Cancel után is kell Release. A hibakódok a `docs/roadmap/M19.6.md` fájlban találhatók.

Példa: `examples/ParallelDemo.sun`. Main ablak nélkül, View grafikával.

Hívások a katalógusból

`std.console.parallel.Async` · `std.console.parallel.Await` · `std.console.parallel.Cancel` · `std.console.parallel.Job` · `std.console.parallel.Parallel` · `std.console.parallel.Release` · `std.console.parallel.Status`
