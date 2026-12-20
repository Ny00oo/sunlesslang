# Több bemenetes regresszióvizsgálat

A tools/regress.py egy vagy két Sunless-verziót ellenőriz az előre rögzített példákon. A futtatóhoz Python 3.11 vagy újabb, jsonschema és a Sunless VM kell. A projekt gyökeréből futtatható a két mellékelt csomag.

~~~sh
make
python3 tools/regress.py examples/compare/suite.json examples/compare/after.sun \
  --baseline examples/compare/before.sun
python3 tools/regress.py examples/resource/suite.json examples/resource/src/App.sun \
  --input examples/resource/data/grid.slas
~~~

A jelölt és a választható alapverzió külön-külön lehet .sun vagy .slb. A futtató verziónként egyszer fordít vagy másol. Ezután minden esethez új VM-folyamatot indít. Egy fordításra vagy egy futásra 30 másodperc jut. A SUNLESS környezeti változó választja ki a közös futtatót.

## Minimális tesztcsomag

~~~json
{
  "schema": "sunless.regression.v1",
  "limits": {"calls": {"max": 1}},
  "cases": [
    {
      "id": "positive",
      "entry": "Score",
      "args": ["7"],
      "stdout": "28\n",
      "limits": {"instructions": {"max": 11}}
    }
  ]
}
~~~

Minden esethez saját azonosító, belépési pont, szöveges argumentumlista és pontos UTF-8 kimenet tartozik. A záró sorvég is számít. A várt VM-hibához add meg a trap mezőt, például "SL-R001" értékkel. A megszakítás előtt kiírt szöveget is ellenőrzi a futtató. A program által visszaadott Failed vagy Err érték a normál kimenet része. A [számtani példák](../../examples/compare/suite.json) két várt túlcsordulást tartalmaznak.

Fájlolvasást csak a --input kapcsoló engedélyez. A tesztcsomag minden esete ugyanazt a bemeneti másolatot látja input néven. A --console engedélyezi a console.write hatást. A JSON-ból egyik engedély sem adható meg. A tesztfájl tartalmát és a futtatott modulokat SHA-256 lenyomat azonosítja.

## Korlátok

A max a jelölt abszolút felső határa. A max_delta a jelölt és az alapverzió különbségének felső határa. A nulla tiltja a növekedést, a −3 legalább három egység csökkenést követel. Az egyenlőség mindkét esetben megfelel. A max_delta használatához kötelező a --baseline. Az esetszintű beállítás csak a megadott mezőt írja felül, a többi közös korlát érvényben marad.

A [tesztcsomag sémája](../../spec/profile/suite.schema.json) sorolja fel az engedélyezett mérőszámokat. Az utasítások, belső hívások és a maximális keretszám mellett a VM memória- és fájlszámlálói korlátozhatók. A csúcsméret bájtban értendő, és csak a VM által nyilvántartott objektumokat méri. A futásidőre ebből nem adható garancia.

A megadott alapverziónak is teljesítenie kell a kimeneti elvárást. Egy ismert hibát javító jelöltet először alapverzió nélkül, abszolút korlátokkal ellenőrizz. Eltérő eredménynél a metrics üres marad. Várt és egyező VM-hibánál a megszakításig mért számlálókat is ellenőrzi a futtató.

## Kilépési kód és jelentés

| Kód | Jelentés |
| --- | --- |
| 0 | Minden eset megfelelt. |
| 1 | Legalább egy kimenet vagy hibakód eltért az elvárástól. |
| 2 | Érvénytelen csomag, előkészítési hiba vagy végrehajthatatlan eset. |
| 3 | Legalább egy mért érték túllépte a megengedett határt. |

Egy esethiba után a többi eset lefut. Többféle hiba esetén a 2-es kód elsőbbséget élvez az 1-essel, az 1-es a 3-assal szemben. Hibás tesztfájl vagy sikertelen előkészítés esetén a diagnosztika a hibakimenetre kerül. A végrehajtott csomag [JSON-jelentése](../../spec/profile/regression-v2.schema.json) a counts összesítést és a cases rendezett listát tartalmazza. A violations mező minden túllépésnél megadja a mérőszámot, a korlát fajtáját, a mért értéket és a határt.

[A mellékelt tesztcsomagok eredményei](regress-results.md) a python3 tools/docs_regress.py paranccsal ismételhetők meg. Ez az elvárásokat változatlanul hagyja.

Az M4.21 verziótól a [hibadiagnosztika](diagnostics.md) leírja az eltérés helyét, a részletek bekapcsolását és a v1 jelentés kiválasztását.

Az M4.22 [strukturált hívási lánca](trace.md) a SUNLESS_PROFILE=json-v2 vagy a --report-version 3 beállítással kérhető.
