# A virtuális gép profilozása

A Sunless könyvtárban a make után futtasd a következő parancsokat. Az első a program normál kimenetét hagyja a terminálon, a második a legtöbb saját utasítást végrehajtó öt eljárást mutatja.

~~~sh
SUNLESS_PROFILE=json ./sunless --allow-read examples/resource/data run examples/resource/src/App.sun SampleBalanced grid.slas 1 2 0 2 2>profile.log
python3 - <<'PY'
import json
from pathlib import Path
report=json.loads(Path("profile.log").read_text().splitlines()[-1])
for row in sorted(report["functions"],key=lambda x:-x["instructions"])[:5]:
    print(row["name"],row["entries"],row["instructions"])
PY
~~~

A változó nélkül a VM nem ír profiljelentést. A SUNLESS_PROFILE=1 megtartja a szöveges fájl- és memóriaszámlálókat, és három összesített értékkel egészíti ki őket. A SUNLESS_PROFILE=json a [v1 séma](../../spec/profile/v1.schema.json) szerinti objektumot írja a szabványos hibakimenet utolsó sorába. A SUNLESS_AUDIT számai ebben a módban mindig a memory mezőben szerepelnek. A program szabványos kimenete és kilépési kódja változatlan.

## Mit számol a VM?

| Mező | Jelentés |
| --- | --- |
| instructions | A megkezdett bájtkódutasítások száma. A hibát kiváltó utasítás beleszámít, az aktív utasításkeret felett visszautasított utasítás kimarad. |
| calls | A megkezdett CALL hívások száma a gyökér nélkül. A mélységi határon elutasított hívás kimarad. |
| max_depth | Az egyszerre aktív keretek legnagyobb száma, a gyökérrel együtt 1 és 128 között. |
| functions | Csak a belépett eljárások szerepelnek a modultábla sorrendjében. Az entries a belépések száma, az instructions a saját utasítások száma. A rekurzív belépések összeadódnak. |
| status, trapped | A VM visszatérési kódja és a futásidejű megszakítás jelzője. A Main szabályosan is visszaadhat nem nulla értéket. |
| memory, files | A VM objektumainak és a fájlolvasásnak a számlálói a keretek felszabadítása után. A peak_bytes a VM által nyilvántartott objektumok csúcsmérete. |

A függvényenkénti belépések összege calls + 1. A saját utasítások összege a teljes instructions érték. A CALL utasítás a hívóhoz tartozik, a meghívott eljárás törzse a saját sorába kerül. Az utasításkeret végén előfordulhat belépett, de még nulla utasítást végrehajtott eljárás.

Fordítási, jogosultsági vagy argumentumhiba esetén, ha a végrehajtás el sem indult, nincs JSON-jelentés. Futásidejű hiba esetén a diagnosztika és a hívási lánc megelőzi a jelentést. Automatizáláskor ellenőrizd a kilépési kódot, az utolsó sor JSON-formátumát és a schema mezőt is.

A profil szerkezeti költséget mér. Egy nagy fájlolvasás akár egyetlen VM-utasításban is megtörténhet. A [három eljárás eredményei](profile-rows.md) a python3 tools/profile_rows.py paranccsal állíthatók elő újra.

Az M4.22 [strukturált hívási lánca](trace.md) a SUNLESS_PROFILE=json-v2 vagy a --report-version 3 beállítással kérhető.

## M10.2 · A gazda által megadott utasításkeret

A `run` és az `exec` alapkerete 1 000 000 VM-utasítás. A `--steps 0` kikapcsolja az utasításlimitet, így a játék időkorlát nélkül folytatható. Csak megbízható kódhoz használd, mert egy végtelen ciklust ilyenkor kézzel kell leállítani. Véges kerethez adj meg 1 és 18446744073709551615 közötti egész számot, például `--steps 50000000000`. A memória-, verem- és fájlhozzáférési korlátok változatlanok. A `--compiler-budget` külön kapcsoló, a `--steps` mellett nem használható. Súgó: `.\sunless.exe --help`. A VM v1 és v2 profilsémái a megadható legnagyobb keretet is lefedik. Összehasonlításhoz mindkét futásban azonos keretet kell használni. A kapcsoló nem módosítja a verem- vagy kupackorlátot, és nem ad fájljogot.

A [0.7.0 önfordítási keret](../M6.4b.md) külön kapcsolója a `--compiler-budget`. A v1 és v2 séma az utasítások és hívások számlálóiban 18446744073709551615-ig enged értékeket. A számlálókat a VM 64 biten kezeli.
