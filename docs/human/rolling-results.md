# M5.7 · Gördülő előzmények

Minden mérés a legutolsó képkockát kérte vissza, módosítás nélkül. A bájtértékek a virtuális gép saját számlálóiból származnak. A teljes folyamat memóriaigénye ettől eltérhet.

| Léptetések | Elérhető sorszámok | Csúcs (bájt) | Foglalások | Felszabadítások | Végén élő (bájt) |
| ---: | --- | ---: | ---: | ---: | ---: |
| 0 | 1–6 | 7728 | 334 | 334 | 0 |
| 1 | 4–9 | 9712 | 550 | 550 | 0 |
| 2 | 7–12 | 11640 | 766 | 766 | 0 |
| 8 | 25–30 | 12144 | 2062 | 2062 | 0 |
| 16 | 49–54 | 12144 | 3790 | 3790 | 0 |
| 32 | 97–102 | 12144 | 7246 | 7246 | 0 |

## Ellenőrzött példák

| Próba | Kérés | Tartomány | Kód | Utolsó x |
| --- | ---: | --- | ---: | ---: |
| start | 1 | 1–6 | 0 | 24 |
| oldest | 4 | 4–9 | 0 | 33 |
| latest | 9 | 4–9 | 0 | 33 |
| expired | 3 | 4–9 | -1 | 33 |
| future | 10 | 4–9 | -2 | 33 |
| earlyEdit | 7 | 7–12 | 0 | 37.5 |
| lastEdit | 12 | 7–12 | 0 | 46.5 |
| overflow | 5 | 4–9 | 0 | 33 |
| conflict | 6 | 4–9 | 0 | 29 |
| long | 97 | 97–102 | 0 | 312 |
| max | 18446744073709551615 | 7–12 | -2 | 42 |
| limit | 1 | 1–6 | -5 | 24 |

[API és mérések](../agent/rolling-api.json) · [Jelentés](../agent/rolling.json) · [Használat](rolling.md)
