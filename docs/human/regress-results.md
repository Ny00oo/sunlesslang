# M4.20 · A regressziós példák eredményei

A különbség a jelölt értéke az alapverzió értékével csökkentve. A várt túlcsordulás is sikeres teszt, ha a hibakód és a kimenet pontosan egyezik.

## compare · 7 sikeres eset

[Elvárások](../../examples/compare/suite.json) · [Jelentés](../agent/regress-score.json)

| Eset | VM-hiba | Mért értékek |
| --- | --- | --- |
| negative | – | instructions 11 (Δ -3), calls 1 (Δ -1), memory.peak_bytes 0 (Δ +0) |
| zero | – | instructions 11 (Δ -3), calls 1 (Δ -1), memory.peak_bytes 0 (Δ +0) |
| positive | – | instructions 11 (Δ -3), calls 1 (Δ -1), memory.peak_bytes 0 (Δ +0) |
| low | – | instructions 11 (Δ -3), calls 1 (Δ -1), memory.peak_bytes 0 (Δ +0) |
| high | – | instructions 11 (Δ -3), calls 1 (Δ -1), memory.peak_bytes 0 (Δ +0) |
| overflow | SL-R001 | instructions 10 (Δ -3), calls 1 (Δ -1), memory.peak_bytes 0 (Δ +0) |
| underflow | SL-R001 | instructions 10 (Δ -3), calls 1 (Δ -1), memory.peak_bytes 0 (Δ +0) |

## resource · 3 sikeres eset

[Elvárások](../../examples/resource/suite.json) · [Jelentés](../agent/regress-resource.json)

| Eset | VM-hiba | Mért értékek |
| --- | --- | --- |
| repeat | – | memory.peak_bytes 476, files.read_at_calls 2, files.direct_bytes 32 |
| gap | – | memory.peak_bytes 484, files.read_at_calls 2, files.direct_bytes 40 |
| invalid | – | memory.peak_bytes 376, files.read_at_calls 1, files.direct_bytes 28 |

