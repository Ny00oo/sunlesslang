# Strukturált hívási lánc

A projekt gyökeréből a make után próbáld ki a [hibás példát](../../examples/trace/Ratio.sun). A Score bemenete az elemek száma. A nulla szándékosan futásidejű hibát vált ki.

~~~sh
SUNLESS_PROFILE=json-v2 ./sunless run examples/trace/Ratio.sun Score 0 2>trace.log
~~~

A VM 4-es kóddal tér vissza. A trace.log utolsó sorában van a [v2 profil](../../spec/profile/v2.schema.json), előtte a szöveges hiba és a hívási lánc. A szabványos kimenet a programé marad. A SUNLESS_PROFILE=json továbbra is az eredeti v1 profilt adja. Az argumentumellenőrzés, fordítás vagy engedélyezés közben elutasított indításnál nem keletkezik VM-profil.

## A hiba értelmezése

Sikeres végrehajtás után a failure értéke null. Megszakításkor a failure.code a VM hibakódja. A failure.instructions a megkezdett utasítások száma, a failure.max_depth az egész futás legnagyobb aktív keretszáma. A failure.frames a hiba pillanatában aktív eljárásokat sorolja fel. A lista hossza a korábbi maximumnál kisebb is lehet.

Az első keret a megszakítás helye, az utolsó a belépési pont. Minden további keretben annak a hívásnak a helye látható, amely az előző sorban szereplő eljárást elindította.

| Mező | Jelentés |
| --- | --- |
| function | A lefordított eljárás neve, a modullal és a típusparaméterekkel, ha ezek a név részei. |
| pc | A modul utasítástáblájának nullától számozott indexe. Másik fordításban megváltozhat. |
| line, column | A fordító által az utasításhoz rendelt forráshely, egytől számozva. |

Az SL-R003 utasításkeret túllépésekor az első keret a következő, már végre nem hajtott utasítást jelöli. Az SL-R004 hívásmélységi hibánál a visszautasított hívás utasítása látszik, új keret nem keletkezik. A VM legfeljebb 128 aktív keretet enged. Rekurziónál ugyanaz az eljárás többször szerepelhet.

A helyadatok a bájtkódhoz tartoznak. A fájl elérési útja, a forrássor szövege, a paraméterértékek és a lokális változók tartalma nem részei a hívási láncnak. A forrás megnyitásához az adott modul fordításakor használt változat kell. Generált utasításokhoz több azonos forráshely is tartozhat. A hibát okozó művelet helye és a kiváltó logikai tévedés helye eltérhet.

## Regressziós ellenőrzés

~~~sh
python3 tools/regress.py examples/trace/suite.json examples/trace/Ratio.sun --report-version 3
python3 tools/regress.py examples/trace/suite.json examples/trace/Guard.sun --report-version 3
~~~

Az első futtatás 1-es kóddal jelzi a váratlan nullával osztást. A második példában a belépési pont kezeli a nulla darabszámot, így mindkét eset teljesül és a kilépési kód 0. [A hívási helyek és a két jelentés](trace-example.md) a python3 tools/docs_trace.py paranccsal állíthatók újra elő.

A [v3 jelentésben](../../spec/profile/regression-v3.schema.json) a cases elemein belül a candidate.failure és a baseline.failure külön vizsgálható. Mindkét mező az adott változat VM-profiljából származik. A várt megszakítás lánca is megmarad, ekkor a matched igaz lehet. A diagnostic.stdout a kimenetben talált eltérést írja le. A failure.frames a végrehajtott program forráshelyeit tartalmazza. Eltérő normál kimenet önmagában nem keletkeztet hívási láncot.

A regressziós jelentés alapértelmezése v2 maradt, az 1-es és 2-es változat használata változatlan. A 3-as változat a Sunless 0.4.21 vagy újabb, json-v2 profilt támogató futtatóját igényli.
