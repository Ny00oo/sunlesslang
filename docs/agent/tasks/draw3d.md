# 3D erőforrások és képkockák

Kövesd a `docs/roadmap/Resources.sun` példát. A textúrát a ciklus előtt töltsd fel a `std.console.resources.Texture` művelettel. Csak sikeres foglalás után használd az azonosítót. A `std.console.draw.Begin3D` használatához és az indexelt kötegekhez nézd meg a `docs/roadmap/Batch.sun` fájlt.

Kilépéskor és részleges betöltési hiba esetén is hívd meg a `std.console.resources.Release` műveletet minden megszerzett azonosítóra. Ismételt betöltés és felszabadítás után ellenőrizd a `std.console.resources.UsedBytes` értékét.
