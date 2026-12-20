# App.SampleBalanced · M4.17

A SampleRow és SampleAdaptive argumentumaival és eredménytípusával használható. A három oszlop egy sorban legyen. Az eredmény a hívás sorrendjét követi.

Egy adatolvasás 64 pont. Egy pixelbájt átvitele 1 pont, tárolása 1 pont. Az összes pixeladat korlátja 64 bájt. A minden stratégiában azonos fejléc a pontozásból kimarad. A táblázat utolsó két oszlopa a fejlécet is tartalmazza.

| Oszlopok | Zárt szakaszok | Pont | ReadAt | Bájt |
| --- | --- | ---: | ---: | ---: |
| 0, 1, 3 | 0–3 | 96 | 2 | 44 |
| 0, 9, 15 | 0–15 | 192 | 2 | 92 |
| 0, 8, 16 | 0–8, 16 | 208 | 3 | 68 |
| 0, 10, 20 | 0, 10, 20 | 216 | 4 | 40 |
| 0, 0, 9 | 0–9 | 144 | 2 | 68 |
| 262143, 0, 131072 | 0, 131072, 262143 | 216 | 4 | 40 |

Azonos pontszámnál a kevesebb olvasás nyer. Ha két azonos méretű hézag közül csak az egyik fér bele a keretbe, a bal oldalit vonjuk össze. A pufferkorlát csak a pixeladatokra vonatkozik. A VM objektumai további memóriát igényelnek.

A [mérés és az értelmezés](batch.md) segít a stratégiák közötti választásban.
