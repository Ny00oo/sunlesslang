# Hatások és jogosultságok

A `sunless --api-json` kimenetében ellenőrizd az effects mezőt. Vezesd végig a hatást a hívókon a Main hatáslistájáig. A `std.text.Equal` tiszta, a `std.console.Write` console.write hatást igényel.

A `docs/agent/effects.json` szabálya szerint ne bővíts automatikusan sem hatáslistát, sem jogosultságot. Kizárólag jóváhagyott konzolhasználatnál futtasd a start példát: `sunless-vm --allow console.write exec hello.slb Main`. Ellenőrizd, hogy engedély nélkül a futtató megtagadja a kiírást.
