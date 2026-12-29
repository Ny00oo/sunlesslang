# Billentyűzet, egér és kontroller

A `docs/roadmap/InputDemo.sun` Setup eljárása egy akcióhoz három bemenetet rendel. Az első képkocka előtt hívd a `std.console.input.Bind` műveletet. Példa az első akció első helyére rendelt szóközre: `(I.Bind [0 0 32] [] [])`, ha az input modul álneve I.

Képkockánként egyszer mintavételezz. A `std.console.input.Started` a lenyomás pillanata, a `std.console.input.Action` a nyomva tartás. Teszteld a koppintást, a tartást és a fókusz elvesztését. Szöveghez használd a ui témát.
