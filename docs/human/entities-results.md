# M5.1 · Az entitástároló felülete

| Eljárás | Argumentumok | Eredmény |
| --- | --- | --- |
| `Entity.Empty` | `–` | `Entity.Store` |
| `Entity.Spawn` | `in body Motion.Body, edit store Entity.Store` | `Option<Entity.Id>` |
| `Entity.Find` | `in id Entity.Id, in store Entity.Store` | `Option<Motion.Body>` |
| `Entity.Destroy` | `in id Entity.Id, edit store Entity.Store` | `Bool` |
| `Entity.Step` | `in paused Bool, in dt F32, edit store Entity.Store` | `Bool` |
| `App.Lifecycle` | `in paused Bool, in dt F32` | `LifecycleResult` |
| `App.Recycle` | `in cycles I32` | `Option<Entity.Id>` |

## Ugyanazon hely újrafelhasználása

Minden törlés után a következő létrehozás ugyanazt a helyet kapja. A mérés végén még egy entitás létrejön. A live_bytes a virtuális gép kilépéskori felszabadítása után mért érték.

| Törlések | Utolsó generáció | Utasítás | VM-csúcs bájtban | live_bytes |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 146 | 600 | 0 |
| 1 | 2 | 339 | 640 | 0 |
| 100 | 101 | 19446 | 640 | 0 |
| 1000 | 1001 | 193146 | 640 | 0 |

[Gépi felület és mérések](../agent/entities-api.json) · [Regressziós jelentés](../agent/entities.json)
