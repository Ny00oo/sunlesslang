# Fordítási és futási hibák

Először különítsd el a fordítás, a bájtkód-ellenőrzés és a futás hibáit. A `sunless-vm verify hello.slb` lépéshez a start témában készített fájl kell. Sikertelen ellenőrzés után fordíts újra az eredeti forrásból.

A futtatás könyvtárában keresd az error mappa aznapi naplóját. Az utolsó JSON-sor code és hint mezőjével kezdd, majd vizsgáld meg a forráshelyet és a legbelső hívást. Ne oszd meg a nyers argumentumokat. Hiányzó műveletnél ellenőrizd a teljes nevet a `sunless --api-json` kimenetében. Javítás után ismételd meg a legkisebb hibázó példát változatlan engedélyekkel.
