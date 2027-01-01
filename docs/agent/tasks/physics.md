# Független testek ütközése

Import: use std.console.physics as P. Rögzített lépésenként egyszer hívd a (P.Step2D [] [bodies walls] []) műveletet. A két lapos List<I32> sorai: x y szélesség magasság vx vy ax ay, illetve x y szélesség magasság. A Step3D három tengelyt használ minden csoportban. Csak statikus akadályokat vizsgál.

Siker esetén a testek számát kapod. -1 után a korábbi eredményt ne alkalmazd új lépésként. Az indexek nullától indulnak. Position és Velocity a következő állapot, Target a fal indexe vagy -1. Time a lépés milliomodrészeiben mér. A Clear felszabadítja az eredményt.

`examples/ParallelPhysicsDemo.sun` · `docs/roadmap/M19.12.md`

Hívások a katalógusból

`std.console.physics.Candidates` · `std.console.physics.Clear` · `std.console.physics.Normal` · `std.console.physics.Position` · `std.console.physics.Step2D` · `std.console.physics.Step3D` · `std.console.physics.Target` · `std.console.physics.Time` · `std.console.physics.Velocity`
