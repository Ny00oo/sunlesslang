# Első program és fordítás

Indulj az `examples/hello/src/App.sun` fájlból. A fájlnév és a modulnév egyezzen. A `use std.console as Console` import után a `std.console.Write` hívása például `(Console.Write ["Szia"] [] [])`. A listák sorrendje in, read, edit. Kezeld a Result mindkét ágát.

Windows alatt a projekt gyökeréből:
```powershell
sunless check examples/hello/src/App.sun
sunless build examples/hello/src/App.sun -o hello.slb
sunless-vm verify hello.slb
```
A Linux referenciafordító build parancsában hagyd el a -o kapcsolót. Új kimeneti nevet válassz. A verify nem futtatja a programot. Engedélyekhez kérd a permissions témát.
