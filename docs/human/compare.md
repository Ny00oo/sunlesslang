# Két Sunless-verzió összehasonlítása

A projekt gyökeréből a make után futtasd a példát. Python 3.11 vagy újabb és a jsonschema csomag szükséges.

~~~sh
python3 tools/compare.py examples/compare/before.sun examples/compare/after.sun Score 7
~~~

A két program egymástól függetlenül lehet .sun vagy .slb. A forrást a program ideiglenes modulba fordítja. Mindkét modult ugyanazzal a VM-mel, belépési ponttal és argumentumlistával futtatja, külön folyamatokban. A SUNLESS környezeti változóval kiválasztható a futtató. A kapcsolókat a két fájl elé írd. A belépési pont utáni összes szöveg a program argumentuma.

## Egy fájl és konzolkimenet

~~~sh
python3 tools/compare.py --input examples/resource/data/grid.slas \
  examples/resource/src/App.sun examples/resource/src/App.sun \
  SampleBalanced input 1 2 0 2
~~~

A --input a megadott fájl egy közös másolatát teszi elérhetővé input néven. A többi fájlt a VM ebből az engedélyből nem érheti el. A programnak az input nevet is át kell adni, ha útvonalat vár. A --console engedélyezi a console.write hatást. Alapértelmezésben mindkét engedély hiányzik. A két futás szabványos kimenete bájtonként kerül összehasonlításra, beleértve a konzolra írt szöveget és a visszatérési értéket. A normál jelentés ezeknek csak a SHA-256 lenyomatát tárolja.

## Az eredmény értelmezése

| Kód | Feltétel |
| --- | --- |
| 0 | A két futás sikeres és a megfigyelt eredmény azonos. |
| 1 | Eltér a kimenet, a kilépési kód vagy a futásidejű hiba első sora. |
| 2 | Az összevetés nem végezhető el. Ellenőrizd a bemenetet, fordítást, engedélyeket és a profil érvényességét. Egy fordításra vagy futásra 30 másodperc jut. |
| 3 | A --fail-on-increase kapcsoló mellett legalább egy követett összesített érték nőtt. |
| 4 | Mindkét futás azonos hibával szakadt meg és a kimenet egyezik. |

Az 1 és 4 esetében a költségtáblák üresek. A 2-es kódnál a diagnosztika a hibakimenetre kerül. A többi esetben a szabványos kimenet a [séma](../../spec/profile/compare.schema.json) szerinti JSON. A result értéke eltérésnél behavior_changed, azonos futásidejű hibánál trapped.

Siker esetén a metrics értékei a korábbi és az új számot és azok előjeles különbségét adják meg. A növekvő és csökkenő értékeket az increases és a decreases listázza. A result lehet increased, decreased vagy mindkét irány esetén mixed. Azonos összesítéseknél a redistributed eljárások közötti átrendeződést, az unchanged egyezést jelez.

A functions lista a saját utasításszám változásának abszolút értéke szerint rendezett. Az entered csak az új futásban, az absent csak a korábbiban elért eljárást jelöl. A changed mindkét futásban szereplő eljárás megváltozott számlálóit mutatja. Egy átnevezés két külön névként jelenik meg. Az elsőként vizsgálandó helyeket a növekvő belépésszám és saját utasításszám alapján válaszd ki. A többlethívás indokoltságát a forrás alapján lehet megítélni.

A vizsgálat egy konkrét bemenetre érvényes. A bájtkód költségmutatói nem mérnek eltelt időt. A VM által visszaadott Failed vagy Err adatérték a kimenet része, nem VM-megszakítás. Két azonos hibaérték is azonos kimenet, ezért a kívánt eredményt funkcionális teszttel is ellenőrizd.

[A két példa mért eredményei](compare-results.md)

## A Score példa határértékei

A kiadás külön ellenőrzése során a két lefordított modul 73 bemenetet kapott. A rögzített értékek −2³¹, −2²⁹−1, −2²⁹, −1, 0, 1, 2²⁹−1, 2²⁹ és 2³¹−1 voltak. A további 64 értéket a Python random.Random(419) példány randint(-2**29, 2**29-1) hívása adta.

A 69 ábrázolható eredményt a 4 × x érték és az azt követő sorvég SHA-256 lenyomatával is ellenőriztük. Mindegyiknél csökkent az utasítások száma. A négy túlcsordulásnál mindkét változat megszakadt. Az összehasonlító mind a négyszer trapped eredményt adott, üres költségtáblával.
