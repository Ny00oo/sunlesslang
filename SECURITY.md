# Hibabejelentés

Biztonsági hibát a projekt gazdájának privát csatornán jelents minimális, érzékeny adatoktól mentes bemenettel, a verzióval és a környezet leírásával. Nyilvános hibabejelentésbe ne kerüljön titok. A csomag helyi fejlesztői eszköz. Idegen forrást csak elkülönített, erőforrás-korlátos folyamatban ellenőrizz. A helyi előnézet nem ad hozzáférés-vezérlést.

A console.write engedély a folyamat standard kimenetére vonatkozik. A program tetszőleges szöveget írhat ide. A VM engedélyvizsgálata önmagában nem biztosít folyamatelszigetelést.

A --allow-read egy folyamatra engedi a kiválasztott könyvtár olvasását. Kizárólag erre szánt, megbízható adatkönyvtárat válassz. Ne tartalmazzon érzékeny fájlt, arra mutató merev hivatkozást vagy eszközfájlt. Az adapter hívásonkénti mérethatára nem korlátozza az összes I/O mennyiségét.

## M6.0 · Írási könyvtárjog

A --allow-write DIR külön írási képességet ad az adott folyamatnak. Csak üres vagy erre elkülönített, a gazda által ellenőrzött könyvtárat használj. A könyvtárfát más folyamat ne mozgassa vagy cserélje futás közben. A jogosultság a megnyitott könyvtárhoz kötődik. A gazda szabjon tárhely- és fájlszámkvótát, mert az egyenkénti 8 MiB-os korlát nem összesített kvóta. A fájlok tartalma nem válik megbízhatóvá a sikeres írástól. A bájtkódot futtatás előtt ellenőrizni kell.

A Linux gazda openat2 használatával, szimbolikus link nélkül nyitja meg a gyökeret. A cél szülőjét a gyökérhez képest RESOLVE_BENEATH, RESOLVE_NO_SYMLINKS és RESOLVE_NO_XDEV mellett nyitja. A fájl O_TMPFILE használatával, legfeljebb 0600 jogosultsággal készül. A linkat AT_EMPTY_PATH csak új nevet hozhat létre. Ha a kernel, a fájlrendszer vagy a folyamat jogosultságai ezt nem támogatják, az írás meghiúsul. Nincs kevésbé szigorú tartalék megoldás. A VM az engedélyt a belépésnél és a WRITE_ALL végrehajtásakor is ellenőrzi.


## Önfordítás

A `--compiler-budget` csak az `exec FILE Compile INPUT OUTPUT` parancshoz ad 4 milliárd utasítást és 64 MiB kezelt memóriát. Csak megbízható driverrel használd. A művelet neve nem hitelesíti a modult. Fájljogokat ez a kapcsoló nem ad. A gazdaadapter külön, ideiglenes olvasási és írási könyvtárat engedélyez. A forrásfájlok összegyűjtése a gazdafolyamat jogosultságaival történik.

## M7.1 · Windows gazda

A VM helyi meghajtón, könyvtárfogantyúhoz viszonyítva nyitja meg a következő útvonalelemet. A Windows-adapter a reparse pointokat, köztük a junctionöket és szimbolikus linkeket elutasítja. A Sunless útvonalakban mindkét platformon tiltott a visszaperjel és a kettőspont, így másodlagos adatfolyam sem adható meg.

Íráshoz használj elkülönített, csak az adott felhasználó számára hozzáférhető NTFS-könyvtárat. A Windows-adapter az örökölt hozzáférési szabályokkal, kizárólagos megnyitással hoz létre egy véletlen nevű ideiglenes fájlt. Sikeres írás és FlushFileBuffers után ugyanabban a könyvtárban nevezi át, felülírás nélkül. Hiba esetén törlést kér. A folyamat megszakítása vagy a törlés hibája után maradhat ideiglenes fájl. A Windows-futtatást és az NTFS-jogosultságokat ebben a környezetben nem tudtuk natívan tesztelni.
