# Privát mentések és adatcsere

A `docs/roadmap/Exchange.sun` a save:0 helyről olvas és a save:1 helyre ír. A `std.fs.ReadAll` felső méretkorlátot kér. Kezeld a hiányzó és hibás mentést. A `std.fs.WriteAll` átveszi a bájtpuffert, a take után ne használd újra.

Az azonosítót és a mentési gyökeret a gazda adja. Külső adatot csak leállított alkalmazáshoz importálj. Külön jóváhagyás nélkül ne írj felül foglalt helyet. A `docs/roadmap/M14.5.md` szerint ellenőrizd a formátumot, majd exportálás után hasonlítsd össze a visszaolvasott adatot.
