# M5.4 · Ellenőrzött állapotsorok

Mindhárom oszlop egy-egy képkocka eredményét adja meg a végrehajtás sorrendjében. A kód a Scheduler.Frame visszatérési kódja.

| Próba | Kódok | X pozíciók | Szimulációs idők | UI-idők | Első eltérés |
| --- | --- | --- | --- | --- | ---: |
| pause | 0 → 0 → 0 | 13 → 13 → 16.5 | 0.5 → 0.5 → 1 | 0.5 → 1.5 → 2 | 0 |
| conflict | 0 → -4 → 0 | 13 → 13 → 16 | 0.5 → 0.5 → 1 | 0.5 → 0.5 → 1 | 0 |
| cycle | 0 → -3 → 0 | 13 → 13 → 16 | 0.5 → 0.5 → 1 | 0.5 → 0.5 → 1 | 0 |
| invalid | 0 → -1 → 0 | 13 → 13 → 16 | 0.5 → 0.5 → 1 | 0.5 → 0.5 → 1 | 0 |
| badTime | 0 → -5 → 0 | 13 → 13 → 16 | 0.5 → 0.5 → 1 | 0.5 → 0.5 → 1 | 0 |
| overflow | 0 → -6 → 0 | 13 → 13 → 16 | 0.5 → 0.5 → 1 | 0.5 → 0.5 → 1 | 0 |
| clamp | 0 → 0 → 0 | 28 → 37 → 46 | 2 → 3 → 4 | 2 → 3 → 4 | 0 |

## Két lejátszás összevetése

A 0 egyezést jelent. Az 1–3 az első eltérő képkocka sorszáma.

| Próba | Első eltérés |
| --- | ---: |
| same | 0 |
| rejoin | 1 |
| planOnly | 2 |
| last | 3 |
| sameResult | 0 |

[API](../agent/replay-api.json) · [Jelentés](../agent/replay.json) · [Használat](replay.md)
