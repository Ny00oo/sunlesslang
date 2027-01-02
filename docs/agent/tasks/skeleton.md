# 2D csontváz és kulcsképkockák

Import: use std.console.resources as R. Hatás: console.write. Az actor egy Composite, a 2. helyet előzőleg SetPart állította be. A szülő indexe kisebb a gyermekénél. A gyökér szülője −1.

    run root:Bool := (R.SetBone [actor 0 -1 32 32 0] [] [])
    run arm:Bool := (R.SetBone [actor 1 0 8 0 0] [] [])
    run link:Bool := (R.BindPart [actor 2 1 4 4] [] [])
    run first:Bool := (R.BoneKey [actor 1 0 8 0 -30] [] [])
    run last:Bool := (R.BoneKey [actor 1 500 8 0 30] [] [])
    run posed:Bool := (R.Pose [actor elapsedMs 1000] [] [])
    run handX:I32 := (R.BonePoint [actor 1 12 0 0] [] [])

A csont helye és szöge a szülőhöz viszonyított. A BindPart utolsó két száma a forgáspont a méretezett részen. A SetPart x és y értéke helyi eltolás. A BonePoint a csont helyi pontját a karakter vásznára vetíti, 0 az X, 1 az Y, 2 a szög. Az idő ezredmásodperc. Nulla periódusnál a szélső kulcsok érvényesek a tartományon kívül. A pozitív periódus az utolsó kulcsot az elsővel köti össze. Csontonként 32 kulcs adható meg.

`std.console.resources.SetBone` · `std.console.resources.BindPart` · `std.console.resources.BoneKey` · `std.console.resources.ClearBoneKeys` · `std.console.resources.Pose` · `std.console.resources.BonePoint`
