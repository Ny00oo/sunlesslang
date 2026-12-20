# Generikus rekordok · M4.7

A [Geometry modul](../../examples/records/src/Geometry.sun) két típust definiál. A Pair két azonos típusú értéket kapcsol össze. A Vector3 koordinátáira a Number megkötés érvényes, így a vektorösszeadás törzsét a fordító már az első hívás előtt ellenőrizheti.

~~~sunless
pub record Pair types [T] [left:T right:T] end
pub record Vector3 types [T requires [Number]] [x:T y:T z:T] end
~~~

A típusargumentumokat minden használatkor ki kell írni. Az [App modul](../../examples/records/src/App.sun) a Geometry típusaiba a G álnéven keresztül helyettesít be.

~~~sunless
pub op Endpoints
  in [a:G.Vector3<I32> b:G.Vector3<I32>] read [] edit [] fx []
  out G.Pair<G.Vector3<I32>>
  give (make G.Pair<G.Vector3<I32>> [left := a right := b])
end
~~~

## Az értékek átadása

A fordító a mezőkbe helyettesített típusok alapján állapítja meg a Copy és az Equatable tulajdonságot. Egyetlen nem másolható mező elég ahhoz, hogy a teljes rekord tulajdonát át kelljen adni. A mezőként nem használt paraméter a típusazonosság része marad.

| Típus | Copy | Következmény |
|---|---|---|
| Pair<Vector3<I32>> | igen | A Main az első végpont kiolvasása után is használhatja a párt. |
| Pair<Text> | nem | A Labels a két bemenetet a (take a) és (take b) kifejezéssel adja át. |
| Vector3<Text> | érvénytelen | A Text nem teljesíti a Number feltételt. |

## Gépi ellenőrzés

A projekt gyökeréből futtasd a következő parancsokat.

~~~sh
./sunless graph examples/records/src/App.sun
./sunless describe examples/records/src/App.sun Endpoints
~~~

A graph recordTemplates listájában a module és name együtt azonosítja a sablont. Az instances csak a konkrét példányokat sorolja fel. A describe elrendezéseiben a typeArguments az eredeti sorrendet őrzi. Ugyanaz a deklaráció azonos argumentumokkal egy elrendezést kap, az import álnevétől függetlenül. Külön modulban deklarált, azonos szerkezetű rekordok eltérő típusok.

## Korlátok és javítás

- A típust a használat előtt deklaráld. A közvetlen önhivatkozás SL-G004 hibát ad. Előre hivatkozás és rekurzív értéktípus nincs.
- Legfeljebb nyolc paraméter adható meg. A teljes példánynév legfeljebb 95 bájt, a mélység legfeljebb 16. A mélységbe a típusargumentumok és a mezők is beleszámítanak.
- SL-G001 esetén ellenőrizd az argumentumok számát, SL-G002 esetén a megkötéseket. A saját generikus variant az [M4.8](variants.md) óta támogatott. Az Option és a Result továbbra is használható.
- A CLI a skalármezőket vesszővel elválasztva fogadja. Beágyazott rekordot Sunless-kódban állíts össze, ahogy az Endpoints teszi. A kimenet JSON.
- Egy sablon önmagában ellenőrizhető. A build parancshoz konkrét művelet is kell.
