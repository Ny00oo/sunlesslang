# M5.2 · Külön tárolt pozíció és sebesség

A [Components modul](../../examples/engine/src/Components.sun) egy Scene rekordban kapcsolja össze az entitások nyilvántartását, a pozíciókat és a sebességeket. Mindkét komponens önállóan jelen lehet vagy hiányozhat. A kapacitás két egyidejű entitás.

## Kipróbálás

A kicsomagolt Sunless könyvtárban futtasd a következő parancsokat. A Filter argumentumai sorrendben a pozíció jelenléte, a sebesség jelenléte, a szünet és a másodpercben mért időlépés.

~~~sh
make
./sunless run examples/engine/src/App.sun Filter true false false 0.5
./sunless run examples/engine/src/App.sun Filter true true false 0.5
./sunless run examples/engine/src/App.sun Reuse
python3 tools/regress.py examples/engine/components.json examples/engine/src/App.sun --report-version 3
~~~

Az első hívásnál a pozíció (10, 2) marad. A másodiknál a (4, −2) sebesség hatására fél másodperc után (12, 1) lesz. Mindkét hívás új jelenetet hoz létre. A Reuse töröl egy kétkomponensű entitást, újra kiosztja a helyét, és a régi azonosítóval megkísérel egy írást és egy törlést. A második generációjú entitás életben marad, mindkét komponense hiányzik.

## A jelenet használata

1. A Components.Empty üres jelenetet ad. A Components.Create lefoglalja az első elérhető helyet, és Option<Entity.Id> értéket ad vissza. A hely betöltöttnek számít akkor is, ha egy komponense sincs.
2. Az AttachPosition és az AttachVelocity csak üres komponenshelyre ír. A foglalt hely, az érvénytelen azonosító és a nem véges szám hamis eredményt ad. A korábbi adat megmarad. Egy komponens cseréjéhez külön leválasztás és csatolás kell, ez a két hívás nem alkot közös tranzakciót.
3. A GetPosition és a GetVelocity eredménye hiányzó komponens és érvénytelen azonosító esetén egyaránt None. Az Alive külön ellenőrzi az entitás létezését. A DetachPosition és a DetachVelocity csak a kiválasztott komponenst távolítja el. A másik komponens és az azonosító megmarad.
4. A Step az élő, teljes komponenspárokat adja át a Motion.Integrate műveletnek. Szünetben a mozgás kimarad. A felületi óra érvényes képkockánként egyszer frissül. Az új pozíciók és az órák együtt lépnek érvénybe. Hibás időlépés vagy nem véges eredmény esetén a teljes jelenet változatlan marad.
5. A Components.Destroy felszabadítja az azonosítót és eltávolítja mindkét komponenst. A hely új generációval válik elérhetővé. A legnagyobb generáció után a hely végleg kiesik.

Az azonosító egy jelenet folytonos életciklusán belül érvényes. A nyilvános rekordok közvetlen szerkesztésével megkerülhetők a modul garanciái. A Scene.registry mezőt a Components műveletein keresztül kezeld. Az Entity.Destroy közvetlen meghívása önmagában nem törli a Scene komponenseit.

## Kompatibilitás

Az Entity.Slot új Bare ága jelöli az önállóan lefoglalt helyet. A korábban fordított M5.1 modulok futnak. A saját forráskódodban az Entity.Slot összes ágát felsoroló match kifejezéseket ki kell egészíteni a Bare ággal. Az Entity.Find továbbra is beágyazott testet keres, így Bare esetén None értéket ad. Az Entity.Active mindkét élő állapotot felismeri.

A [mért hívásszámok és aláírások](components-results.md) a python3 tools/docs_components.py paranccsal generálhatók újra. A tests/components.py két helyen mind a 16 jelenléti kombinációt ellenőrzi.
