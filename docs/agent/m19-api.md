# Sunless M19 – API és VM referencia

A kiadás gazda-API-ja 1.20.0. Az alábbi öt modul 98 műveletet tartalmaz a korábbi és az M19–M20.11-ben bevezetett hívásokkal együtt. A [teljes katalógus](../../spec/api/catalog.json) a többi modullal együtt 172 műveletet ír le. A futtatható fájlban az `--api-json` adja vissza a katalógust.

## Hívási szerződés

A modulhoz válassz rövid nevet, például `use std.console.parallel as P`. A `run` után az eredmény neve és típusa áll. Az `in`, `read` és `edit` argumentumcsoportokat ebben a sorrendben írd ki, az üres listákat is. A hívó eljárás hatása `fx [console.write]`, a gazdánál a szükséges kapcsoló `--allow console.write`. A jogosultság nem engedélyez fájlelérést. A végrehajtó csak az adott VM azonosítóit fogadja el.

## Ütemezés és elkülönítés

A `--threads N` a főszállal együtt értendő. Ugyanazon a kereten osztozik a számítás, az erőforrások előkészítése és a rajzolás. A gazda engedélyezi a műveletet, ellenőrzi a bemeneti típusokat és elszámolja a kereteket. A munkaszál nem kap közvetlen hozzáférést a vendég írható objektumaihoz. A feladatok befejezési sorrendjétől függetlenül a bemeneti index alapján vedd át az eredményeket.

A `vm-batch examples/ParallelVm.slb SumSquares 3 10 100` egy ellenőrzött, tiszta I32 → I32 függvényt futtat külön skaláris VM-ekben. Az 1–32 bemenethez saját lokális változók, hívási és operandusvermek, programszámlálók tartoznak. A függvény által elért kódot szintén ellenőrzi a VM. A részleges hiba nem írja felül a többi bemenet eredményét. [A parancs részletes szerződése](../roadmap/M19.5.md).

A feladat eredményét és hibáját a főszálon értelmezd. A `parallel.Status` értékei: 0 függő, 1 siker, −1 hibás kérés, −2 megszakítás, −3 lépéskeret, −4 veremhatár, −5 túlcsordulás, −6 nullával osztás, −7 időtúllépés, −8 egyéb hiba. A navigáció külön állapotkódokat használ. A Cancel és a Release eltérő művelet. A még futó feladat elengedése bevárhatja a leállást.

A natív fejlesztői felületeket a [szálkészlet](../roadmap/M19.2.md), az [ütemező](../roadmap/M19.3.md) és a [szinkronizáció](../roadmap/M19.4.md) fejezetei írják le. A zárolásokat a motor kezeli. A játékkódban az eredményátadásra és a rögzített időlépésre építs.

## Műveletek

### std.console.parallel

[Feladatok](../roadmap/M19.6.md) · [`--ai-guide jobs`](tasks/jobs.md)

```text
proc std.console.parallel.Async in [job:I32 input:I32 steps:I32] read [] edit [] fx [console.write] out I32
proc std.console.parallel.Await in [ticket:I32 index:I32] read [] edit [] fx [console.write] out I32
proc std.console.parallel.Cancel in [ticket:I32] read [] edit [] fx [console.write] out Bool
proc std.console.parallel.Job in [] read [name:Text] edit [] fx [console.write] out I32
proc std.console.parallel.Parallel in [job:I32 steps:I32] read [inputs:List<I32>] edit [] fx [console.write] out I32
proc std.console.parallel.Release in [ticket:I32] read [] edit [] fx [console.write] out Bool
proc std.console.parallel.Status in [ticket:I32 index:I32] read [] edit [] fx [console.write] out I32
```

### std.console.resources

[Betöltés és erőforrások](../roadmap/M19.8.md) · [`--ai-guide assets`](tasks/assets.md) · [`--ai-guide loading`](tasks/loading.md)

```text
proc std.console.resources.Activate in [ticket:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.AwaitLoad in [ticket:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.BufferAsync in [] read [data:Bytes] edit [] fx [console.write] out I32
proc std.console.resources.BufferByte in [handle:I32 index:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.CachedBytes in [] read [] edit [] fx [console.write] out I32
proc std.console.resources.CancelLoad in [ticket:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.Composite in [width:I32 height:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.SetPart in [actor:I32 slot:I32 frame:I32 x:I32 y:I32 w:I32 h:I32 z:I32 turn:I32 flip:I32] read [name:Text] edit [] fx [console.write] out Bool
proc std.console.resources.PartFrame in [actor:I32 slot:I32 frame:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.RemovePart in [actor:I32 slot:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.CompositePixel in [actor:I32 x:I32 y:I32 channel:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.SetBone in [actor:I32 bone:I32 parent:I32 x:I32 y:I32 angle:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.BindPart in [actor:I32 slot:I32 bone:I32 pivotX:I32 pivotY:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.BoneKey in [actor:I32 bone:I32 ms:I32 x:I32 y:I32 angle:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.ClearBoneKeys in [actor:I32 bone:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.Pose in [actor:I32 elapsed:I32 period:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.BonePoint in [actor:I32 bone:I32 x:I32 y:I32 axis:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.DefineAnimation in [] read [name:Text source:Text] edit [] fx [console.write] out Bool
proc std.console.resources.OpenAnimation in [] read [name:Text] edit [] fx [console.write] out I32
proc std.console.resources.AnimationInfo in [clip:I32 field:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.SetState in [actor:I32 state:I32 clip:I32 priority:I32 interruptible:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.PlayState in [actor:I32 state:I32 blend:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.StepState in [actor:I32 delta:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.StateInfo in [actor:I32 field:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.PendingEvents in [actor:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.NextEvent in [actor:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.LastEvent in [actor:I32 field:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.HitActive in [actor:I32 zone:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.Skill in [kind:I32 life:I32 size:I32] read [name:Text] edit [] fx [console.write] out I32
proc std.console.resources.AttachSkill in [skill:I32 actor:I32 bone:I32 dx:I32 dy:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.StepSkill in [skill:I32 delta:I32 x:I32 y:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.DrawSkill in [skill:I32 cameraX:I32 cameraY:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.SkillInfo in [skill:I32 index:I32 field:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.ApplyAnimation in [actor:I32 clip:I32 elapsed:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.EventCount in [clip:I32 after:I32 through:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.EventInfo in [clip:I32 after:I32 through:I32 index:I32 field:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.FrameCount in [] read [name:Text] edit [] fx [console.write] out I32
proc std.console.resources.FrameAt in [elapsed:I32] read [name:Text] edit [] fx [console.write] out I32
proc std.console.resources.FrameInfo in [index:I32 field:I32] read [name:Text] edit [] fx [console.write] out I32
proc std.console.resources.DrawFrame in [texture:I32 index:I32 x:I32 y:I32 w:I32 h:I32] read [name:Text] edit [] fx [console.write] out Bool
proc std.console.resources.DefineSprite in [] read [name:Text source:Text] edit [] fx [console.write] out Bool
proc std.console.resources.DefineSpriteAsync in [] read [name:Text source:Text] edit [] fx [console.write] out I32
proc std.console.resources.OpenSprite in [] read [name:Text] edit [] fx [console.write] out I32
proc std.console.resources.OpenSpriteAsync in [] read [name:Text] edit [] fx [console.write] out I32
proc std.console.resources.DefineModel in [] read [name:Text source:Text] edit [] fx [console.write] out Bool
proc std.console.resources.DrawBatch in [count:I32] read [commands:List<I32>] edit [] fx [console.write] out Bool
proc std.console.resources.DrawMesh in [model:I32 texture:I32 x:I32 y:I32 z:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.IndexedMesh in [vertices:I32 faces:I32] read [buffer:Bytes] edit [] fx [console.write] out I32
proc std.console.resources.IndexedMeshAsync in [vertices:I32 faces:I32] read [buffer:Bytes] edit [] fx [console.write] out I32
proc std.console.resources.LimitBytes in [] read [] edit [] fx [console.write] out I32
proc std.console.resources.LoadProgress in [ticket:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.LoadStatus in [ticket:I32] read [] edit [] fx [console.write] out I32
proc std.console.resources.Mesh in [faces:I32] read [vertices:Bytes] edit [] fx [console.write] out I32
proc std.console.resources.MeshAsync in [faces:I32] read [vertices:Bytes] edit [] fx [console.write] out I32
proc std.console.resources.OpenModel in [] read [name:Text] edit [] fx [console.write] out I32
proc std.console.resources.OpenModelAsync in [] read [name:Text] edit [] fx [console.write] out I32
proc std.console.resources.Preload in [ticket:I32 priority:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.Release in [handle:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.Sprite in [texture:I32 x:I32 y:I32 w:I32 h:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.StreamBudget in [memory:I32 slices:I32 millis:I32] read [] edit [] fx [console.write] out Bool
proc std.console.resources.StreamStep in [] read [] edit [] fx [console.write] out I32
proc std.console.resources.Texture in [width:I32 height:I32] read [pixels:Bytes] edit [] fx [console.write] out I32
proc std.console.resources.TextureAsync in [width:I32 height:I32] read [pixels:Bytes] edit [] fx [console.write] out I32
proc std.console.resources.TrimCache in [] read [] edit [] fx [console.write] out I32
proc std.console.resources.UsedBytes in [] read [] edit [] fx [console.write] out I32
```

### std.console.physics

[Fizikai lépés](../roadmap/M19.12.md) · [`--ai-guide physics`](tasks/physics.md)

```text
proc std.console.physics.Candidates in [body:I32] read [] edit [] fx [console.write] out I32
proc std.console.physics.Clear in [] read [] edit [] fx [console.write] out Bool
proc std.console.physics.Normal in [body:I32 axis:I32] read [] edit [] fx [console.write] out I32
proc std.console.physics.Position in [body:I32 axis:I32] read [] edit [] fx [console.write] out I32
proc std.console.physics.Step2D in [] read [bodies:List<I32> walls:List<I32>] edit [] fx [console.write] out I32
proc std.console.physics.Step3D in [] read [bodies:List<I32> walls:List<I32>] edit [] fx [console.write] out I32
proc std.console.physics.Target in [body:I32] read [] edit [] fx [console.write] out I32
proc std.console.physics.Time in [body:I32] read [] edit [] fx [console.write] out I32
proc std.console.physics.Velocity in [body:I32 axis:I32] read [] edit [] fx [console.write] out I32
```

### std.console.navigation

[Útkeresés](../roadmap/M19.13.md) · [`--ai-guide navigation`](tasks/navigation.md)

```text
proc std.console.navigation.At in [ticket:I32 agent:I32 index:I32] read [] edit [] fx [console.write] out I32
proc std.console.navigation.Await in [ticket:I32 agent:I32] read [] edit [] fx [console.write] out I32
proc std.console.navigation.Cancel in [ticket:I32] read [] edit [] fx [console.write] out Bool
proc std.console.navigation.Cell in [world:I32 cell:I32] read [] edit [] fx [console.write] out I32
proc std.console.navigation.Decision in [ticket:I32 agent:I32] read [] edit [] fx [console.write] out I32
proc std.console.navigation.Length in [ticket:I32 agent:I32] read [] edit [] fx [console.write] out I32
proc std.console.navigation.Next in [ticket:I32 agent:I32 world:I32 current:I32] read [] edit [] fx [console.write] out I32
proc std.console.navigation.PathAsync in [world:I32 start:I32 goal:I32] read [] edit [] fx [console.write] out I32
proc std.console.navigation.Plan in [world:I32] read [agents:List<I32>] edit [] fx [console.write] out I32
proc std.console.navigation.Release in [handle:I32] read [] edit [] fx [console.write] out Bool
proc std.console.navigation.Snapshot in [cols:I32 rows:I32 wall:I32] read [cells:Bytes] edit [] fx [console.write] out I32
proc std.console.navigation.Status in [ticket:I32 agent:I32] read [] edit [] fx [console.write] out I32
```

### std.console.motion

[Animáció és részecskék](../roadmap/M19.14.md) · [`--ai-guide motion`](tasks/motion.md)

```text
proc std.console.motion.Burst in [index:I32 field:I32] read [] edit [] fx [console.write] out I32
proc std.console.motion.Clear in [] read [] edit [] fx [console.write] out Bool
proc std.console.motion.Spark in [index:I32 particle:I32 field:I32] read [] edit [] fx [console.write] out I32
proc std.console.motion.Step in [steps:I32] read [tracks:List<I32> bursts:List<I32>] edit [] fx [console.write] out I32
proc std.console.motion.Track in [index:I32 field:I32] read [] edit [] fx [console.write] out I32
```

## Teszt és hibakeresés

Futtasd először sorosan, majd azonos bemenettel 2 és 4 szálon. Ne csak az átlagot nézd. Ellenőrizd a hibakódokat, az eredmények sorrendjét és a felszabadítást is. Az [M19.15 profilozó](../roadmap/M19.15.md) a szálak CPU-idejét, soridejét és a várakozásokat méri. A [referenciademók](../roadmap/M19.17.md) nyolc képkockás Quick belépése rövid grafikus próbára szolgál.
