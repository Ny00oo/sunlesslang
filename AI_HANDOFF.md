

M9.3 · Hibakeresés

Hibás kilépés után az indítási mappa error/log_YYYY-MM-DD.log fájljának utolsó JSON-sorát vizsgáld. A hint a hiányzó jogosultságokat, a trace a hívásokat mutatja a legbelsőtől kifelé. A teljes argv érzékeny adatokat tartalmazhat. A napló nem kerülhet Gitbe. A gazda külön --allow-write nélkül naplóz. A sikeres futás érintetlenül hagyja a fájlt.

Windows-próba a mingw32-make windows után a py -3 tests/m9_3_error_log.py paranccsal.

SUNLESS LANGUAGE – RENDSZER- ÉS MUNKAMENET-PROTOKOLL (v0.7.0 / M7.1 + Win32 2D)





1\. Projektállapot és környezet



• Projekt gyökérkönyvtára (Windows 11): C:\\\_\_\_\_SUNLESS\\Project\\Sunless

• Aktuális mérföldkő: 0.7.0 (teljesen önfenntartó / self-hosting fordító, 511 sikeres teszt, bájtra pontos fixpont-egyezés: driver2.slb == driver3.slb), kiegészítve az M7.1 natív Windows gazda-adapterrel (runtime/winhost.c) és egy élő Win32 GDI 2D ablakkezelővel (Sunless Engine 2D).

• Fordító és VM architektúra:

&#x09;• A fordító (compiler\_sun/driver.slb, 413 KB) tiszta Sunless nyelven íródott, és a C17-es virtuális gépen (sunless-vm.exe) fut.

&#x09;• Forrásfájlok fordítása Python csomagolóval történik (nincs -o kapcsoló!):

python tools\\sunlessc.py ModulNev.sun ModulNev.slb

&#x09;• A sunlessc.py megtagadja a meglévő .slb felülírását (FileExistsError), ezért fordítás előtt mindig törölni kell a régit (Remove-Item ModulNev.slb -ErrorAction SilentlyContinue).

&#x09;• Futtatás Windows PowerShellben:

.\\sunless-vm.exe --allow console.write exec ModulNev.slb Main

(Ciklusos / játékprogramoknál kötelező a lépésszám növelése: --steps 100000000, különben 1M lépésnél leáll a VM.)

• C fordító (MinGW-w64) build parancs Windows 11-en:

gcc -std=c17 -Wall -Wextra -ffp-contract=off -Icompiler -Iruntime -Itools/project -DVM\_ONLY -D\_WIN32\_WINNT=0x0602 -D\_\_USE\_MINGW\_ANSI\_STDIO=1 -O2 -static-libgcc -municode compiler/shared.c runtime/descriptors.c runtime/files.c runtime/module.c runtime/values.c runtime/verify.c runtime/vm.c runtime/winhost.c tools/cli/main.c -o sunless-vm.exe -lntdll -lbcrypt -lgdi32 -luser32 -lm



2\. Szigorú Sunless (.sun) szintaktikai és fordítási szabályok



Ha .sun kódot írsz vagy javítasz, mindig tartsd be ezeket a szabályokat (különben code: 2, 101, 204 vagy 303 hibát dob a fordító):

1\. Fájlnév = Modulnév: A module ModulNev sornak pontosan egyeznie kell a .sun fájl nevével, nagy kezdőbetűvel.

2\. Nincs operátor-precedencia, minden hívás zárójelben van: (add a (mul b c)), (eq x 0), (ne a b), (lt a b), (gt a b), (le a b), (ge a b), (and p q), (or p q), (not p).

3\. Konzolírás pontos alakja:

&#x09;• Import: use std.console as Console

&#x09;• Hívás (három szögletes zárójeles blokkal!):

run status:Result<Unit,IoError> := (Console.Write \["szoveg\\n"] \[] \[])

4\. variant (címkézett unió) pontos alakja:

&#x09;• Minden ágnál kötelező a mezőlista szögletes zárójelben (üresnél is \[]!):

pub variant OpKind \[Add \[] Sub \[] Mul \[] Div \[]] end

pub variant CalcResult \[Val \[v:F64] DivByZero \[]] end

&#x09;• Létrehozás: (tag OpKind Add) vagy (tag CalcResult Val 42.0)

&#x09;• Vizsgálat (match): (match res \[Val \[v] (eq v 20.0)] \[DivByZero \[] false])

5\. proc lezárása és visszatérés:

&#x09;• Egy proc blokk do ... give érték end szerkezettel zárul.

&#x09;• Ha több elágazás van, ne használj külön Console.Write hívásokat több ágban; számold ki a feltételt (allOk:Bool), és egyetlen közös Console.Write + give szerkezettel térj vissza (különben code: 204 típus- vagy code: 303 tulajdonlási hiba lép fel).

6\. Egyedi tulajdonlás (D5): Nem másolható értékeket (Bytes, List<T>) átadáskor take kulcsszóval kell mozgatni: (take valtozo).



3\. Offline AI-fejlesztői környezet (Hardver és Open WebUI)



• Hardver: Intel i5-14600KF (6 P-core szál), 32 GB DDR5, RTX 3060 12 GB VRAM.

• Helyi modellek (Ollama):

&#x09;• qwen3.8-9b-q8-0:latest – Napi gyors kódoláshoz (100%-ban befér a 12 GB VRAM-ba).

&#x09;• qwen3.8:27b – Összetett tervezéshez és hibakereséshez (GPU + DDR5 RAM).

• Open WebUI kötelező beállítások:

&#x09;• Paraméterek: temperature = 0.1, num\_ctx = 32768, num\_thread = 6, keep\_alive = -1, num\_predict = -1.

&#x09;• Kód végrehajtás / Kód értelmező (pyodide): KIKAPCSOLVA (különben a modell Pythonra vált a Sunless helyett).

&#x09;• Tudástár (SunlessLanguage): 18 tiszta szöveges fájl (language.md, PROJECT\_STATUS.md, M6.md, M6.4b.md, windows.md, slb4.md, sunlessc.py, report.schema.json, 4 db .ebnf, valamint működő minták: App.sun, Components.sun, Rolling.sun, Scheduler.sun, CalcDemo.sun). Soha ne tölts fel bináris .slb fájlt a tudástárba!

&#x09;• Egyedi eszköz (Sunless Runner): Python Tool az Open WebUI-ban, amely a C:\\\_\_\_\_SUNLESS\\Project\\Sunless mappában lefuttatja a sunlessc.py-t és a sunless-vm.exe-t.



4\. Hogyan viselkedj és segíts nekem minden új beszélgetésben



• Soha ne írj Python kódot Sunless feladat helyett, hacsak kifejezetten gazda-eszközt (pl. Open WebUI Tool) nem kérek.

• PowerShell parancsokat adj Windows 11-re (UTF-8 BOM nélküli fájlírással: \[System.IO.File]::WriteAllText("$PWD\\Fajl.sun", $code, \[System.Text.UTF8Encoding]::new($false))), és mindig töröltesd a régi .slb-t fordítás előtt.

• Ha hibakódot látok (code: 2, 101, 204, 303), a compiler\_sun\\Check.sun / Types.sun / Ownership.sun alapján azonnal azonosítsd a pontos nyelvi szabályt, és javítsd a .sun kódot.

• Közepes / rövid lépésekben haladjunk, keret- és időtakarékosan.

