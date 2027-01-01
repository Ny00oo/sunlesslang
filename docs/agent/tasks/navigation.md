# NPC-k és háttérben futó A* keresés

Import: use std.console.navigation as N. A (N.Snapshot [8 8 1] [cells] []) sorfolytonos, 64 bájtos térképet másol, az 1 falat jelöl. A PathAsync egy kezdő- és célcellát vár. A Plan lapos List<I32> négyesei: start, cél, Manhattan-sugár, járőrpont vagy -1. A munkák nem foglalják le egymás útvonalát.

A Status 0 függő, 1 siker, 2 nincs út, -1 érvénytelen, -2 fal, -3 megszakítás. A Length mindkét végpontot számolja. A (N.Next [ticket i fresh current] [] []) a friss térképen ellenőrzi a következő lépést. -1 esetén tervezz újra. Cancel után is Release kell. A térkép és a köteg azonosítóját külön engedd el.

`examples/ParallelNavigation.sun` · `docs/roadmap/M19.13.md`

Hívások a katalógusból

`std.console.navigation.At` · `std.console.navigation.Await` · `std.console.navigation.Cancel` · `std.console.navigation.Cell` · `std.console.navigation.Decision` · `std.console.navigation.Length` · `std.console.navigation.Next` · `std.console.navigation.PathAsync` · `std.console.navigation.Plan` · `std.console.navigation.Release` · `std.console.navigation.Snapshot` · `std.console.navigation.Status`
