# Skill és részecskeeffektek

Import: use std.console.resources as R. Hatás: console.write.

M20.11 – Animált effektek. A name egy DefineSprite hívással regisztrált SLS1 atlasz neve. Típusok 0–7 sorrendben tűz, jég, villám, energia, por, robbanás, lökéshullám, fegyvernyom.

    run fxId:I32 := (R.Skill [7 1500 16] [name] [])
    run linked:Bool := (R.AttachSkill [fxId actor 3 0 -14] [] [])
    run moved:Bool := (R.StepSkill [fxId dt x y] [] [])
    run count:I32 := (R.SkillInfo [fxId 0 0] [] [])
    run drawn:Bool := (R.DrawSkill [fxId cameraX cameraY] [] [])

A StepSkill időlépése ms, x és y a karakter bal felső világpontja eredeti méretben. Csont nélkül x és y maga az effekt helye. A kamera eltolását csak rajzoláskor vond le a DrawSkill segítségével. A kész effektet Release hívással engedd el.

`std.console.resources.Skill` · `std.console.resources.AttachSkill` · `std.console.resources.StepSkill` · `std.console.resources.DrawSkill` · `std.console.resources.SkillInfo`
