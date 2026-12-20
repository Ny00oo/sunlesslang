# A nullával osztás helye

A hibakód SL-R002. A VM 8 utasítást kezdett meg. A legnagyobb hívásmélység 3 volt.

| Eljárás | Sor | Oszlop | Utasításindex | Forrás |
| --- | ---: | ---: | ---: | --- |
| Divide | 5 | 9 | 2 | `give (div total count)` |
| Average | 10 | 9 | 6 | `give (Divide 84 count)` |
| Score | 15 | 9 | 9 | `give (Average count)` |

A forrásrészleteket a dokumentáció generátora olvasta ki a mellékelt Ratio.sun fájlból. A VM jelentésében csak az eljárás neve és a pozíciók szerepelnek a kereteken belül.

A teszt elvárása szerint üres bemenetnél az eredmény nulla. A Guard.sun az osztás előtt ellenőrzi a darabszámot. A két elemre vonatkozó teszt mindkét változatban 42-t ad.

[Hibás futás](../agent/trace.json) · [Javított futás](../agent/trace-fixed.json)
