## Current task
- M11.2 complete locally on Windows x64 and Alpine Linux x86-64. Base da8fffd plus local M11.1 changes. No commit or publication.

## Changes
- runtime/vm.[ch]: vm_begin, vm_resume (1..4096 instructions), vm_cancel. One active verified module, same thread only. Keep the module, grants and heap configuration stable until completion.
- tools/cli/main.c: optional --timeout-ms, --max-frames, --heap-mib. Embedded compiler keeps its own limits. runtime/watchdog.[ch] owns deadlines, --native-calls and --io-bytes per guest. SLB4 and guest permissions unchanged.
- See docs/roadmap/M11.2.md, tests/vm_slices.c, tests/m11_2_slices.py, Makefile and Windows workflow.

- runtime/isolate.h supervises Windows run/exec with --isolate-ms as first option. Single-process kill-on-close job. Same account. Forced exit skips VM cleanup. Windows WriteAll uses delete-on-close staging plus non-replacing hard link publication. Without reported link support use handle-relative no-replace rename with cancellable delete disposition. FAT32 and exFAT keep deletion armed across rename until publication. Creation before arming can leave an empty file. Other no-link volumes may leave staging files during rename. No wildcard cleanup.
- Watchdog checkpoints in raster2d, raster3d, raycast, value comparison and list conversion, WAV/Vorbis/MIDI decoding.

## Final validation
- Windows x64 NTFS VM, host, log and Apps tests passed. Five tests each passed on FAT32 and exFAT VHDs, including forced termination between rename and disarming. No physical removal or power failure test.
- Recreated missing Linux project commands and regression tools from tests and specifications. Fixed reserved identifiers, module case and type declaration order in demos. M6 game compilation uses --compiler-budget and simulation runs have finite --steps.
- QEMU Alpine x86-64 kernel 6.12.123, GCC 14.2.0. Selfhost matched the tracked driver. Clang ASan+UBSan project, effects, files and host checks passed (53).

- Full Linux make test passed (517 passed, 7 Windows-only skipped). Both clean builds matched across three stages and produced identical reports for 37 modules, 61 runs and 10 generated batches. The reference extractor now checks all 11 host interfaces including nested names and primitive return types.

## Fifth slice validation
- Alpine Linux 3.22 packages on QEMU x86-64, kernel 6.12.115. GCC frame, host and test-m112 passed. Clang ASan+UBSan host and VM groups passed (6+6). windows-check passed after probing wchar_t compatibility.
- Windows x64 all 13 VM cases passed including forced no-link path and score termination before append, after WriteFile and after flush. Host, error log, Apps, names and m90 passed. No physical FAT/exFAT test.

## Fourth slice validation
- Windows 11 x64 NTFS. All 25 local Windows test steps passed including m7_windows (37 modules, 61 runs, two identical bootstrap stages), m7_package and game captures. See docs/roadmap/M11.2.md.
- Final targeted reruns passed for all 11 slice groups (build vm-stage.exe and vm-slices.exe), both sides of publication, audio cancellation/reload and terrain. Frame host passed MSVC ASan and GCC UBSan. VM slice harness passed GCC UBSan.
- No remote run or release.

## Next task
- Await user direction before M11.3. See docs/roadmap/M11.2.md for persistence limitations.

## M11.1 baseline
- Windows regression evidence and known retests in docs/roadmap/M11.1-validation.md. Window and frame contracts in docs/roadmap/M11-architecture.md.

## Previous Apps baseline
- tools/launcher/sunlessapps_win.c launches the sibling CLI for trusted sunapps/*.sun with console.write, read-only sunapps and unlimited steps. Never derive grants from metadata.
- std.fs.ListDir and NameAt use typed SLB4 opcode 46. Keep both packers, compiler, verifier, VM and spec/bytecode/format.md synchronized.

- [Windows Server 2022 CI](https://github.com/Ny00oo/sunlesslang/actions/runs/51485765312) passed mingw32-make windows, py -3 tests/m11_0_sunlessapps.py, the Windows suite, 37 modules / 61 runs and the driver fixed point.
- No manual Windows 11 session or Linux sanitizer run. The requested build targets Windows MinGW only.

M9.3 · Hibakeresés

Hibás kilépés után az indítási mappa error/log_YYYY-MM-DD.log fájljának utolsó JSON-sorát vizsgáld. A hint a hiányzó jogosultságokat, a trace a hívásokat mutatja a legbelsőtől kifelé. A teljes argv érzékeny adatokat tartalmazhat. A napló nem kerülhet Gitbe. A gazda külön --allow-write nélkül naplóz. A sikeres futás érintetlenül hagyja a fájlt.

Windows-próba a mingw32-make windows után a py -3 tests/m9_3_error_log.py paranccsal.

SUNLESS LANGUAGE – RENDSZER- ÉS MUNKAMENET-PROTOKOLL (v0.7.0 / M10.2 + Win32 2D/3D)





1\. Projektállapot és környezet



• Projekt gyökérkönyvtára (Windows 11): C:\\\_\_\_\_SUNLESS\\Project\\Sunless

• M10.2 · Önálló Windows CLI, önfenntartó Sunless fordító és 64 bites VM-utasításkeret.

• Fordító és VM architektúra:

&#x09;• A fordító (compiler\_sun/driver.slb, 413 KB) tiszta Sunless nyelven íródott, és a C17-es virtuális gépen (sunless-vm.exe) fut.

Windows build és célzott próba a projekt gyökeréből

```powershell
mingw32-make windows
py -3 tests/m10_2_unlimited_steps.py
```

A `run` és az `exec` alapkerete 1 000 000 VM-utasítás. A `--steps 0` kikapcsolja az utasításlimitet, így a játék időkorlát nélkül folytatható. Csak megbízható kódhoz használd, mert egy végtelen ciklust ilyenkor kézzel kell leállítani. Véges kerethez adj meg 1 és 18446744073709551615 közötti egész számot, például `--steps 50000000000`. A memória-, verem- és fájlhozzáférési korlátok változatlanok. A `--compiler-budget` külön kapcsoló, a `--steps` mellett nem használható. Súgó: `.\sunless.exe --help`.

```powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
.\sunless.exe --steps 0 --allow console.write run examples\engine3d\SanctumTerrain.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\azarisz.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\SurvivorDemo.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d --allow-write examples\engine2d\save run examples\engine2d\ShooterDemo.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\RaycasterDemo.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\PlatformerDemo.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\WorldDemo.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\AudioDemo.sun
.\sunless.exe --steps 0 --allow console.write run examples\engine2d\Arena.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\SpriteDemo.sun
```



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

