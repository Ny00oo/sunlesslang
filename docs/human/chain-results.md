# M5.6 · Hat képkockás próbák

A két pozíciósor egyetlen futást mutat. A 0 az eltérés hiányát jelöli, a gondolatjel elutasított módosítást.

| Próba | Módosított lépés | Kód | Első eltérés | x az 1–3. lépésben | x a 4–6. lépésben |
| --- | ---: | ---: | ---: | --- | --- |
| same | 2 | 0 | 0 | 13 → 13 → 16.5 | 20.5 → 20.5 → 24.5 |
| restart | 1 | 0 | 1 | 10 → 10 → 13 | 16.5 → 16.5 → 20 |
| propagate | 2 | 0 | 2 | 13 → 16 → 20 | 24.5 → 24.5 → 29 |
| leftEnd | 3 | 0 | 3 | 13 → 13 → 19 | 23.5 → 23.5 → 28 |
| rightStart | 4 | 0 | 4 | 13 → 13 → 16.5 | 23.5 → 23.5 → 28 |
| pause | 5 | 0 | 5 | 13 → 13 → 16.5 | 20.5 → 20.5 → 24.5 |
| last | 6 | 0 | 6 | 13 → 13 → 16.5 | 20.5 → 20.5 → 29.5 |
| overflow | 3 | 0 | 3 | 13 → 13 → 13 | 16.5 → 16.5 → 20 |
| conflict | 4 | 0 | 4 | 13 → 13 → 16.5 | 16.5 → 16.5 → 20 |
| planOnly | 4 | 0 | 4 | 13 → 13 → 16.5 | 16.5 → 16.5 → 20 |
| low | 0 | -1 | – | 13 → 13 → 16.5 | 20.5 → 20.5 → 24.5 |
| high | 7 | -1 | – | 13 → 13 → 16.5 | 20.5 → 20.5 → 24.5 |

[API](../agent/chain-api.json) · [Jelentés](../agent/chain.json) · [Használat](chain.md)
