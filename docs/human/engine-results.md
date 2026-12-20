# M5.0 · Óra és terhelési próba

Egy képkocka 0,5 másodperc. Az induló x koordináták 0-tól a darabszám mínusz egyig terjednek, a sebesség 4 egység másodpercenként. A mozgások összegét és a tényleges belépések számát külön ellenőrizzük.

| Darab | Szünet | Mozgásfrissítés | Órafrissítés | x összeg | Utasítás | VM-csúcs bájtban |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 0 | nem | 0 | 1 | 0 | 47 | 224 |
| 0 | igen | 0 | 1 | 0 | 46 | 224 |
| 1 | nem | 1 | 1 | 2 | 134 | 392 |
| 1 | igen | 0 | 1 | 0 | 86 | 280 |
| 1000 | nem | 1000 | 1 | 501500 | 87047 | 392 |
| 1000 | igen | 0 | 1 | 499500 | 40046 | 280 |

A próba egymás után hozza létre a testeket, és csak az összegüket tartja meg. A csúcs a VM által nyilvántartott objektumokra vonatkozik. A számokból nem becsülhető meg egy teljes ECS memóriaigénye vagy a képkockasebesség.

[Gépi eredmény](../agent/engine-clock.json) · [Regressziós jelentés](../agent/engine.json)
