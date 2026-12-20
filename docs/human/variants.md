# Generikus állapotok · M4.8

A [Loading modul](../../examples/variants/src/Loading.sun) egyetlen típussal írja le a várakozást, a sikeresen előállított adatot és a hibát. A sikeres ág mezője az item nevet kapta, mert a value kulcsszó.

~~~sunless
pub variant State types [T] [
  Pending []
  Ready [item:T]
  Failed [code:I32]
] end
~~~

Az [App modul](../../examples/variants/src/App.sun) L néven importálja a Loading modult. A Texture egy állapotkódot alakít át típusos eredménnyé. A példa rögzített méretekkel szimulálja a betöltést. Fájlműveletet nem végez.

| Bemenet | Texture eredménye | Width |
|---|---|---|
| 0 | Pending | 0 |
| 1 | Ready, 1024 × 512 | 1024 |
| minden más I32 | Failed, az eredeti kóddal | 0 |

## Létrehozás és feldolgozás

A tag után a teljes típusnév és az ág neve áll. Az értékeket a mezők deklarációs sorrendjében kell átadni. A típust üres ágnál is ki kell írni, például `(tag L.State<Size<I32>> Pending)`. A típusazonosságot a deklaráló modul, a típus neve és a rendezett argumentumlista határozza meg.

~~~sunless
pub op ValueOr types [T requires [Copy]]
  in [state:State<T> fallback:T] read [] edit [] fx [] out T
  give (match state
    [Pending [] fallback]
    [Ready [item] item]
    [Failed [_] fallback])
end
~~~

A match minden ágat pontosan egyszer kér. Az ágak sorrendje tetszőleges. Az aláhúzás figyelmen kívül hagy egy mezőt. Az összes ág eredménytípusa megegyezik. A hiányzó ág SL-T003 hibát ad. Ismeretlen vagy ismételt ág, hibás mezőszám vagy típus esetén SL-T001 a hibakód.

A Copy és az Equatable feltételt külön-külön az összes ág összes behelyettesített mezőjére ellenőrzi a fordító. A State<Text> még Pending állapotban sem másolható. A Label művelet a (take name) kifejezéssel átadja a szöveget. A ValueOr a saját Copy megkötése miatt csak másolható T típussal használható.

## Gépi feldolgozás

A graph kimenetének variantTemplates tömbje tartalmazza a sablonokat, az arms az ágakat és mezőiket, az instances pedig a konkrét példányokat. A describe a layouts táblában a behelyettesített mezőket és a typeArguments listát adja vissza. A [gépi minta](../agent/variants.json) a StateDemo projektből származik.

## Határok

- Legfeljebb 8 típusparaméter, 16 ág, áganként 16 mező, 16-os mélység és 95 bájtos konkrét típusnév használható.
- A típust a használat előtt deklaráld. A közvetlen önhivatkozás SL-G004 hibát ad.
- A névleges State és a beépített Result eltérő típusok. A State hibáját match segítségével kezeld. A try továbbra is a Result szabályait követi.
- A parancssori példák skalárokból építik fel a variánst. A visszaadott JSON tag és values mezői az aktív ágat és a rendezett értékeket jelölik.
