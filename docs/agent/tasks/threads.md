# M19 | Szálkeret és elkülönített VM-ek

Indulj a --cpu-info paranccsal. A --threads auto a rendelkezésre álló fizikai magokat veszi alapul. A --threads N 1–256 közötti keret a főszállal együtt, a folyamatnak elérhető logikai szálakra korlátozva. A --single-thread a soros összehasonlítás. A keret nem rögzíti a programot konkrét magokhoz.

A csomagban próbáld ki: --threads 4 vm-batch examples/ParallelVm.slb SumSquares 3 10 100
A skaláris VM-ek saját veremmel, utasításkerettel és hibaállapottal dolgoznak. A hívások eredménye bemeneti sorrendben érkezik. A munkaszál nem rajzolhat, nem írhat a világba, és nem indíthat újabb feladatot. A natív mutex, barrier, szemafor és atomikus műveletek a motor belső eszközei.

A --ai-guide után válassz témát. jobs: tiszta számítás egyetlen forrásból. loading és assets: háttérbetöltés és erőforrások. physics, navigation, motion: kötegelt szimuláció. profiling: mérés és renderelés.

A vendégoldali motorhívásokhoz fx [console.write] és külön --allow console.write kell. A főszál gyűjtse az eredményeket, majd stabil sorrendben módosítsa a jelenetet. Ellenőrizd a soros eredményt is.

Példa: `examples/ParallelVm.sun`. Leírás: `docs/roadmap/M19.5.md`.
