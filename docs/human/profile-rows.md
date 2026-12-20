# VM-utasítások a ResourceDemo mintavételében

Egy mérés egyetlen mintahármast kér a 262 144 oszlopos RGBA8 sorból. A számok az adott futásban ténylegesen végrehajtott bájtkódra vonatkoznak. A legnagyobb utasításszámú eljárást a saját utasításai alapján választjuk ki. A fejléc beolvasása is szerepel az adatokban.

| Oszlopok | Eljárás | Utasítás | Hívás | Mélység | Bájt | Legtöbb saját utasítás |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| 0, 1, 3 | SampleRow | 749 | 63 | 9 | 44 | Texture.Unwrap (96) |
| 0, 1, 3 | SampleAdaptive | 1104 | 77 | 9 | 40 | Rows.Split (138) |
| 0, 1, 3 | SampleBalanced | 834 | 65 | 11 | 44 | Texture.Unwrap (96) |
| 0, 9, 262143 | SampleRow | 749 | 63 | 9 | 1048604 | Texture.Unwrap (96) |
| 0, 9, 262143 | SampleAdaptive | 1108 | 78 | 9 | 40 | Rows.Split (142) |
| 0, 9, 262143 | SampleBalanced | 1106 | 77 | 9 | 72 | Rows.Split (138) |
| 262143, 0, 131072 | SampleRow | 749 | 63 | 9 | 1048604 | Texture.Unwrap (96) |
| 262143, 0, 131072 | SampleAdaptive | 1108 | 78 | 9 | 40 | Rows.Split (142) |
| 262143, 0, 131072 | SampleBalanced | 1109 | 78 | 9 | 40 | Rows.Split (142) |

Egy ReadAt utasítás különböző méretű adatblokkokat olvashat. A VM-utasításszám ezért önmagában nem jósolja meg a futásidőt. [A sorozatmérés módszere](batch.md) és [a teljes profilok](../agent/profile-rows.json) együtt értelmezhetők.
