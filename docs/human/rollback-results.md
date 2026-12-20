# M5.5 · Visszaállítási próbák

Az első eltérés a teljes terv és jelenet alapján értendő. Egyezéskor 0 szerepel. Elutasításkor a táblázat az eredeti történetet mutatja.

| Próba | Pont | Ág kódja | Első eltérés | Tervkódok | X pozíciók |
| --- | ---: | ---: | ---: | --- | --- |
| restart | 0 | 0 | 0 | 0 → 0 → 0 | 13 → 13 → 16.5 |
| resume | 1 | 0 | 0 | 0 → 0 → 0 | 13 → 13 → 16.5 |
| branch | 1 | 0 | 2 | 0 → 0 → 0 | 13 → 16 → 20 |
| last | 2 | 0 | 3 | 0 → 0 → 0 | 13 → 13 → 16 |
| finished | 3 | 0 | 0 | 0 → 0 → 0 | 13 → 13 → 16.5 |
| fixConflict | 1 | 0 | 2 | 0 → 0 → 0 | 13 → 13 → 16.5 |
| afterError | 2 | 0 | 0 | 0 → -4 → 0 | 13 → 13 → 16.5 |
| overflow | 1 | 0 | 2 | 0 → -6 → 0 | 13 → 13 → 16 |
| planOnly | 1 | 0 | 2 | 0 → -3 → 0 | 17 → 17 → 26 |
| rejoin | 0 | 0 | 1 | 0 → 0 → 0 | 10 → 10 → 17 |
| low | -1 | -1 | – | 0 → 0 → 0 | 13 → 13 → 16.5 |
| high | 4 | -1 | – | 0 → 0 → 0 | 13 → 13 → 16.5 |

[API](../agent/rollback-api.json) · [Jelentés](../agent/rollback.json) · [Használat](rollback.md)
