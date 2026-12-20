# M4 lezárása · 0.4.22

Az M4 kilépési feltétele a többmodulos fájlfeldolgozás önálló, offline felépítése, végrehajtása és a hibás adatok kezelése. A Sunless-M4.23.zip az M4 végleges állapota. Az M4.23 az utolsó M4-es fejlesztési mérföldkő.

- A modulfeloldás, a generikus típusok és eljárások, a Main, a szöveg, a fájlolvasás és az explicit gazdaengedélyek a ResourceDemo programban együtt futnak.
- A [teljes tesztnapló](test-results-M4.txt) 394 normál és 394 ASan + UBSan tesztet, hét példaprojektet és a korábbi SLB4 modul ellenőrzését tartalmazza. A LeakSanitizer ki volt kapcsolva. A platform Linux x86-64.
- Az [offline próba](offline-M4.txt) a lefordított ResourceDemo modult forrás nélküli munkakönyvtárból futtatta. A Main érvényes bemenetre 0, sérült fájlra 2, hiányzó fájlra 1 értéket adott vissza az exec felületen.
- A [forrástérkép](human/source-map.md) opcionális. A végrehajtáshoz nem kell forrás vagy térkép. A kivonatok ellenőrzéséhez fordító és egyező forráskészlet kell.

Az M4 lezárásával a Linux VM és a hozzá tartozó eszközök stabil kiindulópontot adnak. A teljes nyelvi terv további feladatai közé tartozik a natív kódgenerálás, a párhuzamos futtatás és a további platformok támogatása. D6 és D7 nyitott.

A v0.3 ütemterv az M4 után önálló ágakat sorol fel. Az M5 a motor felé vezető G1 ág első gyakorlati lépéseit fogja össze. A G0 szünetpróba és az M4 modulrendszere az előfeltétel. A fejlesztés az M5.0 grafika nélküli világfrissítéssel indul.
