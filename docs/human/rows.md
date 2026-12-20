# RGBA8 pixelsorok a ResourceDemo projektben

A koordináták nullától indulnak. A függvények az fs.read hatást igénylik. A fájl elérési útja az engedélyezett könyvtárhoz képest relatív. Az [API gépi leírása](../agent/rows.json) tartalmazza a paraméterek típusát és sorrendjét.

| Hívás | Eredmény siker esetén |
| --- | --- |
| ReadRow grid.slas 0 | A teljes első sor, hexadecimálisan ff0000ff00ff00800000ff00 |
| ReadSpan grid.slas 1 1 2 | A második sor 1. és 2. indexű pixele, 10203040ffffffff |
| SampleRow grid.slas 1 2 0 1 | A második sor színei a megadott oszlopsorrendben, first, second és third mezőben |

A ReadSpan utolsó argumentuma darabszám. A [kezdőoszlop, kezdőoszlop + darabszám) intervallumnak egy soron belül kell maradnia. Üres szakasz megengedett a sor végén is. A Rows modul először a kezdőpontot ellenőrzi, majd a maradék hosszhoz hasonlítja a darabszámot. Így a túl nagy U64 érték nem okoz átfordulást. Érvénytelen koordináta esetén a hibakód -15. Egy olvasással legfeljebb 2 097 152 pixel kérhető, a nagyobb szakasz hibakódja -16.

A SampleRow három oszlop minimumától a maximumáig olvas mindkét végponttal együtt. A Texture.SampleBuffer egyetlen rövid ByteView kölcsönzéssel dolgozik. Az oszlopok ismétlődhetnek. A hívó megőrzi a puffer tulajdonjogát. A fájl végig ugyanazon a leírón marad nyitva. A méret és a módosítási idő ellenőrzése mellett is előfordulhat észrevétlen párhuzamos írás. A művelet nem garantál atomi pillanatképet.

## Mérési módszer

A projekt gyökeréből a make után futtatható a python3 tools/bench_rows.py parancs. A [mérési napló](../bench-rows.json) 3 bemelegítő kör után esetenként és változatonként 31 mérést tartalmaz, váltakozó sorrenddel. A két út ugyanazt a modult használja. Egy folyamat egy virtuális gépben adja vissza a három színt. A Separate háromszor hívja a SamplePartial eljárást. Az időbe a folyamatindítás és a modul betöltése is beleszámít. A teszt ellenőrzi a színeket, a lezárásokat és a pufferfelszabadítást.

A direct_bytes a közvetlenül beolvasott adatot méri, beleértve a fejlécet. A read_at_calls logikai hívásokat számol, egy híváshoz több rendszerhívás tartozhat. A vm_peak_bytes a VM által nyilvántartott objektumok együttes csúcsmérete. A három külön olvasás 3 × (28 + 4) = 96 bájt. A közös olvasás 28 + 4 × szakaszhossz bájt. A 17 pixeles egyenlőség kizárólag az adatmennyiségre vonatkozik.

## Az M4.15 mérései Linux x86-64 rendszeren

| Szakasz pixelben | Közös olvasás bájtban | Közös VM-csúcs bájtban | Közös medián ms | Külön medián ms |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 32 | 476 | 4,3007 | 4,1009 |
| 3 | 40 | 484 | 4,2829 | 4,3666 |
| 17 | 96 | 540 | 4,3823 | 4,5000 |
| 18 | 100 | 544 | 4,4268 | 4,6331 |
| 262 144 | 1 048 604 | 1 049 048 | 4,6396 | 4,4215 |

A külön olvasások minden esetben 96 bájtot és 708 bájt VM-csúcsot igényeltek. A közös olvasásnál a ReadAt hívások száma hatról kettőre csökkent. Távoli minták esetén a köztes pixelek költsége miatt érdemes több rövid tartományt használni. A külön SamplePartial hívások jelenleg újra megnyitják a fájlt, így fájlcsere esetén eltérő verziókat láthatnak.

<!-- adaptive -->
## App.SampleAdaptive

| Oszlopok a hívás sorrendjében | Adatszakaszok | ReadAt fejléccel | Összes bájt |
| --- | ---: | ---: | ---: |
| 1, 1, 1 | 1 | 2 | 32 |
| 2, 0, 1 | 1 | 2 | 40 |
| 2, 0, 2 | 2 | 3 | 36 |
| 0, 1, 8 | 2 | 3 | 40 |
| 8, 0, 4 | 3 | 4 | 40 |
<!-- adaptive -->

A SampleAdaptive argumentumai megegyeznek a SampleRow argumentumaival. A táblázat példáihoz mindig az összes megadott oszlopot tartalmazó sor szükséges. A grid.slas három oszlopos, így azon az első három példa futtatható.

A Rows.Adaptive összeadás nélkül választja ki a három U64 oszlop középső értékét. Ha a rendezett koordináták közötti mindkét különbség legfeljebb egy, a korábbi Rows.Sample eljárás végzi az olvasást. Egyébként a Split a legnagyobb oszlopot és a sort még az első pixel olvasása előtt ellenőrzi. Ezután a bal, majd a jobb szélső szakaszt olvassa. Külön középső olvasás csak két hézag esetén kell. Az Arrange helyreállítja a kért sorrendet. Hiba esetén a teljes kérés sikertelen, részleges színhármas nem kerül a hívóhoz.

A 8 MiB-os korlát egy olvasásra érvényes. A SampleAdaptive ezért akkor is működhet, ha a két szélső pixel közötti teljes szakasz egyben túl nagy lenne. A program által kért bájtok száma és a háttértár fizikai adatforgalma eltérhet. A kevés bájtért több ReadAt hívásra lehet szükség.

## M4.16 mérések

A [nyers eredmények](../bench-adaptive.json) hét koordinátahármasra, stratégiánként 31 mért és 3 bemelegítő futásra vonatkoznak. A futtatási sorrend körönként eltolódik. Mindhárom művelet ugyanazokat a színeket adta.

| Oszlopok | Módszer | Bájt | ReadAt | VM-csúcs bájtban | Medián ms |
| --- | --- | ---: | ---: | ---: | ---: |
| 4, 4, 4 | Separate | 96 | 6 | 708 | 4,7871 |
| 4, 4, 4 | SampleRow | 32 | 2 | 476 | 4,7409 |
| 4, 4, 4 | SampleAdaptive | 32 | 2 | 476 | 4,7852 |
| 12, 10, 11 | Separate | 96 | 6 | 708 | 4,8075 |
| 12, 10, 11 | SampleRow | 40 | 2 | 484 | 5,1949 |
| 12, 10, 11 | SampleAdaptive | 40 | 2 | 484 | 4,852 |
| 0, 1, 3 | Separate | 96 | 6 | 708 | 4,6896 |
| 0, 1, 3 | SampleRow | 44 | 2 | 488 | 4,533 |
| 0, 1, 3 | SampleAdaptive | 40 | 3 | 956 | 4,528 |
| 0, 1, 262143 | Separate | 96 | 6 | 708 | 4,7842 |
| 0, 1, 262143 | SampleRow | 1048604 | 2 | 1049048 | 5,1643 |
| 0, 1, 262143 | SampleAdaptive | 40 | 3 | 956 | 4,7138 |
| 0, 5, 16 | Separate | 96 | 6 | 708 | 4,6464 |
| 0, 5, 16 | SampleRow | 96 | 2 | 540 | 5,1134 |
| 0, 5, 16 | SampleAdaptive | 40 | 4 | 940 | 4,9459 |
| 0, 5, 17 | Separate | 96 | 6 | 708 | 5,0199 |
| 0, 5, 17 | SampleRow | 100 | 2 | 544 | 4,7902 |
| 0, 5, 17 | SampleAdaptive | 40 | 4 | 940 | 5,0123 |
| 262143, 0, 131072 | Separate | 96 | 6 | 708 | 4,5649 |
| 262143, 0, 131072 | SampleRow | 1048604 | 2 | 1049048 | 4,8352 |
| 262143, 0, 131072 | SampleAdaptive | 40 | 4 | 940 | 4,5285 |
