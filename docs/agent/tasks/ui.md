# Magyar szövegbevitel és vezérlők

A `examples/engine/src/WidgetDemo.sun` fájl mellett tartsd meg a TextField, Controls, Interface és Widgets modulokat. Csak a fókuszban lévő mező fogadjon szöveget. A `std.console.input.TextCount` által jelzett tartományban olvasd a `std.console.input.TextAt` kódpontjait. A TextField kezeli a külön érkező magyar ékezeteket.

A fókuszléptetés hagyja ki a letiltott elemeket. Nyitott párbeszédablak alatt a háttér gombjai ne kapjanak eseményt. Fordítsd le az `examples/engine/src/WidgetChecks.sun` fájlt checks.slb néven. A `sunless-vm exec checks.slb Hungarian` elvárt eredménye 0.
