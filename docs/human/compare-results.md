# Összehasonlított programváltozatok

## Score 7

A második változat eltárolja a Double eredményét. A két futás azonos szabványos kimenetet és kilépési kódot adott.

| Mérőszám | Korábbi | Új | Eltérés |
| --- | ---: | ---: | ---: |
| instructions | 14 | 11 | -3 |
| calls | 2 | 1 | -1 |

[Gépi jelentés](../agent/compare.json) · decreased

| Eljárás | Belépések eltérése | Saját utasítások eltérése |
| --- | ---: | ---: |
| Double | -1 | -4 |
| Score | +0 | +1 |

## ResourceDemo

A kiinduló példányban a SampleBalanced ideiglenesen a Rows.Adaptive eljárást hívja. A második példány a kiadott Rows.Balanced eljárást használja. Azonos bemenet a grid.slas 1. indexű sorának 2, 0, 2 oszlopa. A köztes pixel beolvasása eggyel kevesebb olvasást igényel.

| Mérőszám | Korábbi | Új | Eltérés |
| --- | ---: | ---: | ---: |
| instructions | 1102 | 834 | -268 |
| calls | 77 | 65 | -12 |
| max_depth | 9 | 11 | +2 |
| memory.peak_bytes | 952 | 484 | -468 |
| memory.allocations | 53 | 44 | -9 |
| files.read_at_calls | 3 | 2 | -1 |
| files.direct_bytes | 36 | 40 | +4 |

[Gépi jelentés](../agent/compare-resource.json) · mixed
