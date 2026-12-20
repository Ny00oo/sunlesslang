# M5.2 · Mért hívások és API

A Filter minden esetben fél másodperces időlépést kapott. A táblázat a VM által mért hívásszámokat tartalmazza.

| Pozíció | Sebesség | Szünet | Motion.Integrate | World.Time |
| --- | --- | --- | ---: | ---: |
| nem | nem | nem | 0 | 1 |
| igen | nem | nem | 0 | 1 |
| nem | igen | nem | 0 | 1 |
| igen | igen | nem | 1 | 1 |
| igen | igen | igen | 0 | 1 |

## Eljárások

| Név | Argumentumok | Eredmény |
| --- | --- | --- |
| `Components.Empty` | `–` | `Components.Scene` |
| `Components.Create` | `edit scene Components.Scene` | `Option<Entity.Id>` |
| `Components.Destroy` | `in id Entity.Id, edit scene Components.Scene` | `Bool` |
| `Components.Alive` | `in id Entity.Id, in scene Components.Scene` | `Bool` |
| `Components.GetPosition` | `in id Entity.Id, in scene Components.Scene` | `Option<Motion.Position>` |
| `Components.GetVelocity` | `in id Entity.Id, in scene Components.Scene` | `Option<Motion.Velocity>` |
| `Components.AttachPosition` | `in id Entity.Id, in item Motion.Position, edit scene Components.Scene` | `Bool` |
| `Components.AttachVelocity` | `in id Entity.Id, in item Motion.Velocity, edit scene Components.Scene` | `Bool` |
| `Components.DetachPosition` | `in id Entity.Id, edit scene Components.Scene` | `Bool` |
| `Components.DetachVelocity` | `in id Entity.Id, edit scene Components.Scene` | `Bool` |
| `Components.Step` | `in paused Bool, in dt F32, edit scene Components.Scene` | `Bool` |
| `Entity.Reserve` | `edit store Entity.Store` | `Option<Entity.Id>` |
| `Entity.Active` | `in id Entity.Id, in store Entity.Store` | `Bool` |
| `Entity.Generation` | `in i I32, in store Entity.Store` | `U64` |
| `App.Filter` | `in position Bool, in velocity Bool, in paused Bool, in dt F32` | `Selection` |
| `App.Reuse` | `–` | `ReuseResult` |

[Gépi felület és mérések](../agent/components-api.json) · [Regressziós jelentés](../agent/components.json)
