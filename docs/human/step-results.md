# M5.8 · Egyedi és csoportos léptetés

A mérés az induló hat lépést és az utolsó állapot lekérdezését is tartalmazza. A memóriaadatok a VM saját foglalásaira vonatkoznak.

| Elérhető sorszámok | Belépési pont | Bővítések | Scheduler.Frame | VM-utasítás | Csúcs (bájt) | Élő bájt a végén |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1–6 | StepFrames | 0 | 12 | 13448 | 7728 | 0 |
| 1–6 | RollingFrames | 0 | 12 | 13447 | 7728 | 0 |
| 2–7 | StepFrames | 1 | 19 | 21343 | 8912 | 0 |
| 3–8 | StepFrames | 2 | 26 | 28235 | 9128 | 0 |
| 4–9 | StepFrames | 3 | 33 | 36162 | 10000 | 0 |
| 4–9 | RollingFrames | 1 | 21 | 23056 | 9712 | 0 |
| 25–30 | StepFrames | 24 | 180 | 195160 | 12288 | 0 |
| 25–30 | RollingFrames | 8 | 84 | 90319 | 12144 | 0 |
| 49–54 | StepFrames | 48 | 348 | 376872 | 12288 | 0 |
| 49–54 | RollingFrames | 16 | 156 | 167191 | 12144 | 0 |
| 97–102 | StepFrames | 96 | 684 | 740296 | 12288 | 0 |
| 97–102 | RollingFrames | 32 | 300 | 320935 | 12144 | 0 |

## Ellenőrzött példák

| Próba | Kérés | Tartomány | Kód | Utolsó x |
| --- | ---: | --- | ---: | ---: |
| start | 1 | 1–6 | 0 | 24 |
| oldest | 2 | 2–7 | 0 | 28.5 |
| latest | 7 | 2–7 | 0 | 28.5 |
| expired | 1 | 2–7 | -1 | 28.5 |
| future | 8 | 2–7 | -2 | 28.5 |
| earlyEdit | 3 | 3–8 | 0 | 24.5 |
| lastEdit | 8 | 3–8 | 0 | 37.5 |
| overflow | 7 | 3–8 | 0 | 24 |
| conflict | 6 | 2–7 | 0 | 24.5 |
| long | 97 | 97–102 | 0 | 312 |
| batch | 9 | 4–9 | 0 | 33 |
| limit | 1 | 1–6 | -5 | 24 |

[API és mérések](../agent/step-api.json) · [Jelentés](../agent/step.json) · [Használat](step.md)
