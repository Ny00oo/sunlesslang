# M5.3 · Ellenőrzött képkockák

A RunFrame kimenete minden sorban bájtról bájtra egyezik az elvárt eredménnyel. A sorrend a tervet mutatja. Szünetben a rendszerhívások kimaradnak.

| Próba | Kód | Sorrend | x | vx | Szimuláció | UI |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| accelerateFirst | 0 | 2 → 1 → 3 | 13 | 5 | 0.5 | 0.5 |
| moveFirst | 0 | 1 → 2 → 3 | 12.5 | 5 | 0.5 | 0.5 |
| transitive | 0 | 1 → 2 → 3 | 13 | 5 | 0.5 | 0.5 |
| readOnly | 0 | 1 → 2 → 3 | 10 | 4 | 0.5 | 0.5 |
| independent | 0 | 1 → 2 → 3 | 10.5 | 4 | 0.5 | 0.5 |
| paused | 0 | 2 → 1 → 3 | 10 | 4 | 0 | 0.5 |
| readWrite | -4 | – | 10 | 4 | 0 | 0 |
| writeWrite | -4 | – | 10 | 4 | 0 | 0 |
| cycle | -3 | – | 10 | 4 | 0 | 0 |
| brokenTask | -1 | – | 10 | 4 | 0 | 0 |
| brokenEdge | -2 | – | 10 | 4 | 0 | 0 |
| badTime | -5 | – | 10 | 4 | 0 | 0 |
| rollback | -6 | 1 → 2 → 3 | 10 | 4 | 0 | 0 |

[API](../agent/scheduler-api.json) · [Jelentés](../agent/scheduler.json) · [Használat](scheduler.md)
