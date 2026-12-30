# SUNBOOT v1 – betöltő és kernel közötti adatformátum

Az [M17.0](../../docs/roadmap/M17.0.md) natív indítási terve.
Minden mező előjel nélküli, little-endian egész, kivéve a nyolcbájtos
azonosítót. A mezők között nincs kitöltés. A címek fizikai bájtcímek.
A formátum a Sunless saját, normalizált térképét írja le.

## Fejléc

| Eltolás | Bájt | Tartalom |
|---:|---:|---|
| 0 | 8 | ASCII SUNBOOT és egy nulla bájt |
| 8 | 2 | Verzió, pontosan 1 |
| 10 | 2 | Fejlécméret, 64 |
| 12 | 4 | Teljes hossz, pontosan 64 + 24 × darabszám |
| 16 | 4 | Tartományok száma, 1–4096 |
| 20 | 4 | Egy tartomány mérete, 24 |
| 24 | 8 | A blokk kezdőcíme, azonos az átadott címmel |
| 32 | 8 | A belépő első bájtja egy code tartományban |
| 40 | 8 | Induló verem teteje, a stack tartomány kizáró felső határa |
| 48 | 8 | ACPI RSDP címe vagy 0 |
| 56 | 8 | Fenntartott, nulla |

A blokk legfeljebb 98 368 bájt. A fejléc előtt ellenőrizni kell, hogy a
64 bájt olvasható. A maradék átvétele előtt a méretet a betöltő által
leképezett, előre korlátozott ablakhoz kell mérni. A blokk nem igazolhatja
saját olvashatóságát. A referenciaolvasónak a hívó adja át a már lemásolt,
pontos hosszúságú pillanatképet és a függetlenül ismert fizikai címet.

## Tartományok

A 64. bájttól minden rekord egy 8 bájtos kezdet, 8 bájtos hossz,
4 bájtos típus és 4 nulla bájt. A féloldalt nyílt [kezdet, vég)
intervallumok cím szerint növekvők, nem fedhetik egymást. A kezdet és
a pozitív hossz 4096 többszöröse. A kezdet kisebb 2⁴⁷-nél, a hossz
legfeljebb 2⁴⁷ mínusz a kezdet. A betöltő ezen felül a processzor tényleges
címszélességét is érvényesíti. A hiányzó részeket tilos kiosztani.
A nulla lap kimarad vagy reserved. Ismeretlen rekord elutasítandó.

| Típus | Név | Használat |
|---:|---|---|
| 0 | reserved | Firmware, MMIO, hibás, ismeretlen vagy átmenetileg lefoglalt lapok |
| 1 | free | Egyedül ezek oszthatók ki, legalább egy rekord kell |
| 2 | code | Kernelkód, olvasható és futtatható, legalább egy |
| 3 | rodata | Csak olvasható, nem futtatható |
| 4 | data | Kerneladatok, írható, nem futtatható |
| 5 | stack | Pontosan egy, legalább 16 KiB, teteje kisebb 2⁴⁷-nél |
| 6 | info | Pontosan egy, a blokk címén kezdődik és az összes rekordot befogadja |
| 7 | tables | Aktív laptáblák, legalább egy rekord |
| 8 | acpi | Megőrzendő firmware-táblák |
| 9 | display | Legfeljebb egy, a képpuffer foglalása, még nincs képformátum |

Nem nulla RSDP esetén a cím 16 bájtra igazított, és a kezdő 36 bájt
egyetlen acpi tartományban van. A későbbi ACPI-olvasónak külön ellenőriznie
kell a tartalom azonosítóját, hosszát, ellenőrzőösszegét és hivatkozásait.
A térkép érvényessége nem igazolja a táblák tartalmát, a tényleges
lapjogokat vagy a kernelkép eredetét.

A v1 szándékosan csak helyet foglal a képpuffernek. M17.4 előtt a geometria,
a pixelkódolás és a sorhossz verziózott kiterjesztést igényel. A v1 olvasó
elutasítja az eltérő verziót, a plusz bájtokat és az ismeretlen jelzőket.
A [tesztvektorok](../../tests/m17_0_boot.py) a kódolást saját konstansokkal
állítják elő. Futtatás a projekt gyökeréből:

```sh
python3 -B tests/m17_0_boot.py
```
