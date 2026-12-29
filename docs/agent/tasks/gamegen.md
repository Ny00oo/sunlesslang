# Játék készítése kérésből

A `python tools/gamegen.py create "Kék kristálygyűjtő játék 6 pontig" Proba` új mappába írja a forrást, a teszteket és a leírót. A helyi értelmező lámpás, gyűjtő- és reflexjátékot támogat. Más ötletnél a brief parancs az AI-nak szánt feladatot adja vissza. A válasz UTF-8 JSON-fájlját az ingest ellenőrzi. Lásd `docs/roadmap/M15.4.md`.

Ellenőrizd a game mezőben az értelmezést és a validation alatt a próbákat. Javítás után használd a `python tools/gamegen.py review Proba` parancsot. Mutasd meg a felhasználónak a jogosultság jelentését és a package_sha256 értéket. A kérés, az AI válasza és a sikeres teszt nem ad engedélyt. Csak az adott változat kifejezett jóváhagyása után készülhet el a csomag. A telepítés és az indítás külön művelet.
