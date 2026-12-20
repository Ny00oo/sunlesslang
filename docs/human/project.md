# Sunless projektek · M4.2

## Első alkalmazás

A kicsomagolt Sunless könyvtárból indítsd a példát. A fordító elérési útját az SL változó őrzi meg könyvtárváltáskor.

~~~sh
SL="$PWD/sunless"
"$SL" init Demo
cd Demo
"$SL" check
"$SL" project --json
"$SL" run
echo "$?"
file=$("$SL" build)
"$SL" verify "$file"
"$SL" exec "$file" Main
~~~

A run a Main visszatérési értékét folyamatkódként adja át, siker esetén csendben marad. Az exec tesztparancs ugyanazt az értéket kiírja. Könyvtárhoz a kiinduló könyvtárból használd a `"$SL" init Math --lib` parancsot. A létrehozás új könyvtárat igényel. A projekt nevét egyetlen ASCII azonosítóként add meg, legfeljebb 63 karakterrel.

## Projektleíró

A Sunless.project fájl legfeljebb 4096 bájt lehet. Minden kötelező mező egyszer fordul elő, a sorrend szabad. Soronként kulcs és érték szerepel szóközzel vagy tabulátorral elválasztva. Üres sorok és # jellel kezdődő megjegyzéssorok megengedettek.

~~~text
format 1
name Demo
kind app
edition 0.4
source src
module App
~~~

| Kulcs | Szabály |
|---|---|
| format | A projektleíró formátuma jelenleg 1 |
| name | Azonosító, a kimenet fájlnevének eleje |
| kind | app vagy lib |
| edition | A támogatott nyelvi kiadás 0.4 |
| source | Egyetlen gyökér, pont vagy perjellel elválasztott azonosítók |
| module | A kezdőmodul ponttal tagolt neve a forrásgyökér alatt |

A keresés a munkakönyvtárból a legközelebbi Sunless.project fájlig halad felfelé. Hibás belső projekt esetén leáll. A leíró és a forrásút nem lehet szimbolikus link. A source és a module értéke egyenként legfeljebb 191 bájt. A `source code/src` és `module Test.App` pár a code/src/Test/App.sun fájlt jelöli ki. A gráfba az innen elérhető modulok kerülnek.

Az app kezdőmoduljában kötelező a `pub proc Main` üres in, read és edit listákkal és I32 kimenettel. Az fx listában a [console.write](effects.md) és az [fs.read](files.md) is megadható. A 0 siker, 1–255 alkalmazáshiba. A tartományon kívüli eredmény SL-J006 üzenetet és 1-es kódot ad. A lib ellenőrzéséhez nem kell Main. A csak típusokat tartalmazó könyvtár is ellenőrizhető. A jelenlegi SLB formátum legalább egy műveletet igényel, ezért ilyen könyvtárnál a kimenet null. A könyvtár bájtkódja az exec paranccsal tesztelhető. Más modulok továbbra is a forrásból importálnak.

## Automatikus ellenőrzés és fordítás

A check --json és a project --json sikertelen ellenőrzéskor a diagnosztikai sémát követi. A projektleíró hibáinál a forrás Sunless.project. Egyéb fájlnevek a forrásgyökérhez képest értendők. Csak sikeres jelentésből használj fel lenyomatot.

A project --json sikeres válaszában a graph.snapshotId a leíró eredeti bájtjainak és az M4.1 gráflenyomat 64 kisbetűs hexadecimális karakterének összefűzéséből számított SHA-256. A munkakönyvtár helye nem része. A projektparancsoknál a graph.snapshotId már ezt az összetett azonosítót jelöli. A build a projekt könyvtárához viszonyított build/Név-lenyomat.slb útvonalat írja ki. A project --json ezt előre jelzi, a fájl csak a build után létezik.

A fordító előbb egy külön könyvtárban elkészíti a kimenetet, majd merev hivatkozással teszi közzé ugyanazon a fájlrendszeren. Azonos név esetén bájtonként ellenőriz. Azonos tartalom esetén sikerrel tér vissza, eltérésnél érintetlenül hagyja a fájlt. A régi változatok megmaradnak. A fájlneves build továbbra is kizárólag új fájlt hoz létre.

## A fizikai példa ellenőrzése

~~~sh
SL="$PWD/sunless"
cd examples/project
"$SL" project --json
"$SL" run
echo "$?"
"$SL" run Game.sun Step 0.5 10,20,30 4,-2,6
~~~

Az App.Main meghívja a Game.Step eljárást. Ha a számított hely (12, 19, 33), a program 0-val lép ki. Bármely eltérő komponens 1-et eredményez. A fájlnévvel indított utolsó parancs kiírja a koordinátákat.

| Kód | Jelentés |
|---|---|
| SL-J001 | Létrehozási hiba vagy hiányzó, nem olvasható projekt |
| SL-J002 | Hibás leíró, hiányzó, ismeretlen vagy ismételt kulcs |
| SL-J003 | Hibás forrásgyökér vagy elérhetetlen kezdőfájl |
| SL-J004 | Hiányzó vagy hibás Main |
| SL-J005 | Könyvtár indítása vagy művelet nélküli build |
| SL-J006 | A Main eredménye kívül esik a 0–255 tartományon |
| SL-J007 | A kimenet nem hozható létre, vagy más tartalom van a helyén |
