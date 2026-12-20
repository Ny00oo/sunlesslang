# SLB3 · Hatások és konzol

Az SLB3 az [SLB2](slb2.md) kiterjesztése. A fejléc első négy bájtja ASCII SLB3. A számlálók, a típustábla, a kis bájtsorrend, a helyadatok és a záró SHA-256 változatlanok. A fordító akkor ír SLB3-at, ha legalább egy összekapcsolt függvény deklarál hatást. Ez az importált std.console.Write műveletre is igaz.

Minden függvény out mezője után és a lokális típusok előtt egy 32 bites előjel nélküli maszkszó áll. 0 esetén nincs hatás, 1 jelenti a console.write jogot. Minden más érték érvénytelen. A régi verziók implicit maszkja 0. A CALL céljának maszkja a hívó maszkjának részhalmaza legyen. Az ellenőrző ezt a nem elérhető utasításoknál is vizsgálja.

A 31-es WRITE_TEXT utasítás a std.console.Write első gazdaadaptere. Az argumentum a Result<Unit,IoError> típusindexe. A verem tetejéről egy Text értéket vesz át, és egy eredményt helyez vissza. A verem magassága változatlan. Az IoError pontosan egy code:I32 mezőt tartalmazó rekord. A betöltő ellenőrzi a típusszerkezetet és az utasítás hatásmaszkját. SLB1 és SLB2 alatt az utasítás érvénytelen.

A gazda engedélye nem kerül a fájlba. A futtató a belépési ponton és a kiírás előtt ellenőrzi az engedélyt. A név önmagában nem kapcsol be gazdafunkciót. Az ellenőrzőösszeg sérülésjelzésre szolgál, a kód eredetét nem igazolja.
