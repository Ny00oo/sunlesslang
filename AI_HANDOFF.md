## Current task
- M19.6 parallel API on 4b5b7bd. Desktop remains paused at M18.9 RC1.

## Changes
- runtime/vm_batch.c executes independently budgeted scalar calls on the job scheduler. vm_i32.h shares checked arithmetic with the serial VM. See docs/roadmap/M19.5.md and examples/ParallelVm.sun. M19.6 adds std.console.parallel in API 1.6.0. See docs/roadmap/M19.6.md and examples/ParallelDemo.sun.

## Validation
- Windows and Alpine Linux test-parallel passed. Linux ASan/UBSan sample passed. Windows M11.2/3/4 and M16.5/6/7 passed. Both packaged launchers checked.
- One earlier Windows test-pool process handle count mismatch. Unchanged reruns passed. A separate 20-cycle sample stayed at 64 handles. Cause unresolved.
- Next upon request M19.7 async resource manager. Keep grants and mutable VM objects off workers. Preserve preflight validation and deterministic output order.

## M18.9 history
- M18.9 Desktop RC1 on d33ac81. Local candidate, no release publication.
- Verified in packaged QEMU with --check-rc (three profiles, 153 events and 38 frames each). Five package tests passed. Physical J4025/UHD 600 validation remains open.

## Changes
- tools/desktop_rc.py packages both images. Keep desktop-v1.raw and offline data exchange compatible. See docs/roadmap/M18.9.md.

## Validation
- Run make test-native-boot and make test-desktop-rc. No later milestone defined. Await explicit publication request.

## M18.6 history
- M18.6 on 115da7d. See docs/roadmap/M18.6.md. Run make test-native-savefs test-native-vm test-native-compositor and make test-native-boot.
- F10 uses two SaveFS 0/1 records for offline SLB4 modules. Keep import opt-in, validation separate from execution and user documents isolated in 0/0.
- Next upon request is M18.7 standard user data formats. Physical M17.13 Console validation is still pending.

## M18.5 history
- M18.5 on aa5321b. See docs/roadmap/M18.5.md. Run make test-native-savefs test-native-desktop test-native-compositor and make test-native-boot.
- Desktop F9 owns SaveFS 0/1, separate from 0/0 documents. Keep invalid or unknown preferences read-only and preserve Esc rollback.
- Next upon request is M18.6 application center. Physical M17.13 Console validation is still pending.

## M18.4 history
- M18.4 on 3bbed3a. See docs/roadmap/M18.4.md. Run make test-native-savefs and make test-native-boot.
- Desktop F8 uses a dedicated persistent SaveFS disk. Preserve the 0/0 scope, transient check disks and 80 KiB Desktop-only kernel slot.
- Next upon request is M18.5 system settings. Physical M17.13 Console validation is still pending.

## M18.3 history
- M18.3 on 4f038ec. See docs/roadmap/M18.3.md. Run make test-native-desktop test-native-compositor and make test-native-boot.
- Preserve modal launcher input, pinned app identities, F7 visibility and the six-layer compositor limit.
- Next upon request is M18.4 file manager. Physical M17.13 Console validation is still pending.

## M18.2 history
- M18.2 on ad7026b. See docs/roadmap/M18.2.md. Run make test-native-apps and make test-native-boot.
- Desktop slots 1-4 are persistent private clients. Preserve slot 0 for WM, bounded rounds, per-generation checks and supervisor-owned composition.
- Next upon request is M18.3 desktop shell. Physical M17.13 Console validation is still pending.

## M18.1 history
- M18.1 on 9784771. See docs/roadmap/M18.1.md. Run make native-desktop, make test-native-compositor and make test-native-boot (62 QEMU boots).
- Keep the compositor buffers supervisor-owned. Preserve straight ARGB blending, bounds checks, cursor damage and full-render equivalence. The four demo layers are not independent applications.
- Next upon request is M18.2 concurrent isolated applications. Physical M17.13 Console validation on J4025 / UHD 600 is still pending.

## M18.0 history
- M18.0 on 62eb326. See docs/roadmap/M18.0.md. Build with make native-desktop. Run make test-native-desktop and make test-native-boot (62 QEMU boots).
- Preserve checked Ring 3 window transitions and the separate Desktop, Console and Live images. Demo panes share a single framebuffer. No arbitrary client applications yet.
- Next upon request is M18.1 compositor. Physical M17.13 Console validation on J4025 / UHD 600 is still pending.

## M17.13 RC history
- M17.13 RC on 7019baa. See docs/roadmap/M17.13.md. Build with make native-console and test with make test-native-boot (59 boots). The pyz runs a disposable suite by default, --play uses persistent profiles.
- The system owns approval and pre-charges a full round in both SaveFS slots. Only Square executes in the isolated VM. The trusted UI still runs in the kernel.
- Pending acceptance on physical J4025 / UHD 600. A QEMU report on that host is useful but cannot certify physical boot. Do not equate M16.4 data with M17.13. No physical writes.

## M17.12 history
- M17.12 on c9f707e. See docs/roadmap/M17.12.md. Run make test-native-boot (52 boots) or --image sunless.img --install-check for eight isolated VM boots.
- Only private disposable targets. Keep the USB source read-only and SaveFS detached during installation. Verify the payload before writing sector zero. No physical device access.
- Next upon request is M17.13 offline Console release candidate on reference hardware.

## M17.11 history
- M17.11 on 683b7d6. See docs/roadmap/M17.11.md. Run make test-native-boot (44 boots). Use --image sunless.img --sound-check for the eight isolated speaker tests.
- Keep the single optional QEMU PIT2 channel bounded, SFX1 decoding in Ring 3 and IRQ0 expiry independent of input. No PCM mixer or new SLB4 opcode.
- Next upon request is M17.12 live boot and installation on a disposable virtual disk only.

## M17.10 history
- M17.10 on 0c7dd8b. See docs/roadmap/M17.10.md. Run make test-native-boot (36 boots) and tests/m17_10_vm.py with the hosted compiler, VM and report paths.
- Keep SLB4 parsing in Ring 3, the input page read-only and the pure subset bounded. Preserve SaveFS and the HAL checks. The demo displays the actual embedded result.
- Next upon request is M17.11 bounded audio with silent fallback.

## M17.9 history
- M17.9 on ea4cde2. See docs/roadmap/M17.9.md. Run make test-native-boot (23 QEMU boots, hosted HAL contract and final ELF checks). The kernel links runtime/frame.c, window.c and save.c directly. Hal is supervisor-owned. No external program loader yet.
- Keep the existing .tmp/native/saves.raw and sky record compatible. Use the hal-test image only with disposable storage. Keep the 64 KiB load slot and integer-only ABI in mind.
- Next upon request is M17.10, a verified SLB4 sample on the native VM, invalid module rejection and cleanup. No physical media.

## M17.8 history
- M17.8 on be39817. See docs/roadmap/M17.8.md. Run make test-native-boot (22 cases). The integer-only probes run at CPL3 on the bootstrap CPU. No external binaries or native SLB4 execution yet.
- Keep the dedicated task pool, IRQ frame offsets and PIT preemption tests in sync. The QEMU task-live variant checks PS/2 focus change before budget expiry. SaveFS and xHCI remain supervisor-owned.
- Next upon request is M17.9 native HAL backend and C runtime services. No physical media.

## M17.7 history
- M17.7 on 868b400. See docs/roadmap/M17.7.md. Run make test-native-boot (21 boots). tests/native_savefs.c covers T05/T06 with a RAM disk.
- QEMU only. Read-only boot image, dedicated transitional virtio-blk at 00:09.0. Preserve .tmp/native/saves.raw for --show. Avoid physical devices. Keep storage DMA separate from xHCI.
- Trusted kernel selects profile/app. No user-process isolation yet. Next upon request is M17.8 scheduling and hardware-backed isolation.

## M17.6 history
- M17.6 on 5e59b89. See docs/roadmap/M17.6.md. Run make test-native-boot (15 cases) and tools/native_boot.py --image .tmp/native/sunless.img --usb-cycles 90 with Python 3.
- QEMU q35 only. One xHCI slot and EP0, no HID report consumption. PS/2 remains the input path. Keep DMA pages reserved, even on failure. No physical media.
- Next upon request is M17.7 storage and filesystem.

## M17.5 history
- M17.5 on f24ace7. See docs/roadmap/M17.5.md. Run make test-native-boot for host input tests and 13 QEMU cases. The interactive PS/2 loop retains its surface. STATIC_REFERENCE preserves M17.4 captures.
- Next upon request is M17.6 PCI/USB discovery, removal and invalid descriptor handling. QEMU only.

## M17.4 history
- M17.4 local on e32c279. See docs/roadmap/M17.4.md and spec/native/boot-v2.md. Run make test-native-boot. QEMU QMP captures verified at 1024x768 and 800x600, 11 boot cases including no VGA and bad stride. Linux C tests passed normally and under ASan/UBSan. Identical Alpine/Windows images.
- Next upon request: M17.5 keyboard and mouse. Current visual test frees the software surface after presenting, masks IRQ0 and halts. Keep a deterministic capture path when adding an event loop. Preserve v1 serial and v2 graphics checks. No physical media.

## M17.3 history
- M17.3 local on 605412c. See docs/roadmap/M17.3.md and make test-native-boot. QEMU x86-64 q35 with PIC/PIT, eight boots including fatal #UD. Windows/Alpine image hashes match. ASan + UBSan host layout/memory/timer checks passed. Single CPU, no scheduler. IRQ0 records expirations, no callbacks. Keep the temporary mapping under local IRQ exclusion.
- Next upon request: M17.4 framebuffer. SUNBOOT v1 has no geometry. Version any extension, preserve the v1 tests, reserve GOP pages and map them explicitly before use. No physical media.

## M17.2 history
- M17.2 local on b00e4f9. See docs/roadmap/M17.2.md. Run make test-native-boot with the M17.1 tools. Seven QEMU attempts passed, including guard, NX, write protection and rollback. Native C tests passed normally and with ASan/UBSan. Windows and Alpine images matched.
- Next upon request: M17.3 interrupts and timers. Extend the minimal GDT/TSS and vector 14 IST in native/faults.h. Page-table access currently relies on one CPU, masked IRQs and one temporary mapping. Do not enable preemption across window access. No physical media.

## M17.1 history
- M17.1 implemented locally on 5c44656. See docs/roadmap/M17.1.md. Run make test-native-boot with Zig 0.13, QEMU and OVMF. Seven VM boots, ten contract tests, host C validators under ASan/UBSan, 56 Windows groups passed. Windows and Alpine produced identical images. No physical media.
- Next upon request: M17.2 physical and virtual memory management. Preserve reserved and omitted ranges, bootstrap tables and transition page until safe handoff. Do not treat initial identity mappings as a general allocator.

## M17.0 history
- M17.0 architecture baseline on 5960cee. See docs/roadmap/M17.0.md, M17.0-threats.md and spec/native/boot-v1.md. This is a host-only contract, not bootable firmware. The M16.7 runtime and SLB4 are unchanged.
- Run python -B tests/m17_0_boot.py or make test-native-contract. Ten tests passed on Windows and Alpine under QEMU. Linux test-frame passed normally and with ASan + UBSan.
- Next after owner request: M17.1 UEFI boot in QEMU/OVMF, serial markers and a negative fixture on disposable virtual media. No physical disk operations.

## Previous milestones
- M16.7 local. See docs/roadmap/M16.7.md. Ship tools/combine.py output with both native launchers. Alpine x86_64 Xvfb exercised all six builds and Beacon through menu launch, Escape and return. Linux uses X11 software graphics, no sound or gamepad. VM-only SLM1 API 1.5.0.

## Current task
- M16.6 implemented locally on 66cf6fd. Windows run/exec accepts --renderer software (default), opengl (strict 3.3 core), auto (prefer GL). See docs/roadmap/M16.6.md for hybrid CPU/GPU coverage. Keep the software baseline and managed launch rules.
- 55 Windows groups passed after retest. Relative pointer check initially returned 80, then passed twice with --pointer and once with --opengl. On RTX 3060 tested strict rejection and fallback via test-only unsupported context, real Core 3.3, scaled view, terrain, input, and bytecode. Packaged 208 checksums verified and three benchmark launches per mode. No FPS comparison or UHD 600 GL measurement.
- Alpine QEMU passed test-frame (also ASan/UBSan), test-benchmark, windows-check and non-graphical renderer selection. No full Linux suite or remote CI. M17.0 awaits approval.

## M16.5 baseline
- M16.5 implemented locally on ed9c3a9. Trusted local run/exec only, --vm-unlimited opts into step-free execution and expandable heap and frames. Keep managed quotas, compiler ceilings, file limits and grants. See docs/roadmap/M16.5.md.
- 54 Windows groups passed. After the diagnostic argument fix, five focused tests, CLI validation, bootstrap, packaging, 207 checksums and three benchmark window smoke tests passed. The first independent packaging attempt lacked screenshots, supplied from the passing M16.5 graphical tests.
- Alpine QEMU passed four targeted tests normally and using ASan/UBSan VM before the diagnostic parsing fix. Full Linux suite and remote CI not run. Next is M17.0 after approval.

## M16.4 baseline
- M16.4 complete. Official device is Intel Celeron J4025 / UHD 600. Reassessed the verified Zorin OS 18.1 samples using the approved device profile. All time and memory checks passed. See docs/benchmarks/m16.4-zorin-j4025.json.
- Windows validation covered 53 groups. An unrelated tests/effects.py invocation failed on the Windows CLI. The intended make test-effects passed all seven tests. After adding Linux support, rechecked hardware, guides, CLI, bootstrap, packaging, 206 checksums and the complete Windows control run. See docs/benchmarks/m16.4-control.json for the summary.
- Alpine QEMU passed targeted benchmark and guide checks, sanitize-api, five hardware tests and the six-round Linux zipapp run with offline verification. No full Linux suite or remote CI. See docs/roadmap/M16.4.md for packaging.
- Next milestone after owner approval is M17.0, architecture and threat model.

## M16.3 baseline
- MathMage, MageRules, MageBook and MageArt in examples/engine/src implement the reference game. Package examples/engine/math-mage.json as packages/MathMage.sunapp. Keep save:0 format in sync with tools/math_mage.py. Parent review checks the PIN and reads only the selected profile without switching players.
- Run mingw32-make windows test-math-mage. Six Windows tests include live play and restart. Also exercised installation, approval, all four spells and review via the family UI in a temporary store. No remote CI or reference hardware validation.
- Append future M16 items under "Mi változott M16 -ban?".

## M16.2 baseline
- Preserve the local family policy, profile-specific save scope and exact installation approvals. See docs/roadmap/M16.2.md.

## M16.1 baseline
- Preserve offline SUNAPP1 management, F2 and the existing profile-free save format. See docs/roadmap/M16.1.md.

## M16.0 baseline
- Preserve windowed and full-screen library modes, input handling and read-only sunapps. See docs/roadmap/M16.0.md.

## M15.5 baseline
- Preserve the local model benchmark and replay support. See docs/roadmap/M15.5.md.

## M15.4 baseline
- Preserve offline gamegen and digest-bound approvals. Never auto-grant permissions.

## M15.3 baseline
- Preserve isolated pipeline tests, schema 1 JSON diagnostics and packaging of verified bytecode.

## M15.2 baseline
- Preserve the two standalone templates and the game and desktop task guides. See docs/roadmap/M15.2.md.

## M15.1 baseline
- Preserve the task guide index, generated API signatures and full Windows guide. See docs/roadmap/M15.1.md.

## M15.0 baseline
- Preserve the generated API catalog, reference adapters and checked lifecycle state retry. See docs/roadmap/M15.0.md.

## M14.5 baseline
- Preserve stopped-app data exchange and private slots. See docs/roadmap/M14.5.md.

## M14.4 baseline
- Preserve supervised lifecycle, exact grants, limits and independent session locks. See docs/roadmap/M14.4.md.

## M14.3 baseline
- Preserve the SUNAPP1 package contract and non-executing Main checks.

## M14.2 baseline
- Preserve Interface.sun, Hungarian composition and widget navigation.

## M14.1 baseline
- Preserve the four reusable controls and std.console.draw.Glyph.

## M14.0 baseline
- Preserve std.console.input, action bindings and Unicode input. See docs/roadmap/M14.0.md.

## M13.7 baseline
- Preserve optional voxel modules and checked save:0 format. See docs/roadmap/M13.7.md.

## M13.6 baseline
- Preserve deterministic A* path selection. See docs/roadmap/M13.6.md.

## M13.5 baseline
- Preserve particle limits and deterministic spell timing. See docs/roadmap/M13.5.md.

## M13.4 baseline
- Preserve fixed-tick sprite playback and atomic transform updates. See docs/roadmap/M13.4.md.

## M13.3 baseline
- Preserve fixed-step character movement and shared box and terrain queries. See docs/roadmap/M13.3.md.

## M13.2 baseline
- Preserve the 2D collision, trigger and tile contracts. See docs/roadmap/M13.2.md.

## M13.1 baseline
- Preserve epoch-scoped IDs, eight entities per scene and frame-boundary transitions. See docs/roadmap/M13.1.md.

## M13.0 baseline
- Preserve GameLoop and FixedGame semantics. See docs/roadmap/M13.0.md.

## M12.5 baseline
- Preserve six render profiles and reviewed visual references. See docs/roadmap/M12.5.md.

## M12.4 baseline
- Preserve scalar fallback and optional SSE2 parity. See docs/roadmap/M12.4.md.

## M12.3 baseline
- Preserve indexed mesh validation, shadow casters and per-triangle accounting. See docs/roadmap/M12.3.md.

## M12.2 baseline
- Preserve handle lifetime, resource quotas and the API 1.1.0 contracts documented in docs/roadmap/M12.2.md.

## M12.1 baseline
- See docs/roadmap/M12.1.md and docs/benchmarks/m12.1-windows.json. Keep 600x400 as the default. The fixed control matched M12.0 frame hashes.

## M12.0 baseline
- See docs/roadmap/M12.0.md and docs/benchmarks/m12.0-windows.json. Keep the 600x400 control and per-trial peaks.

## M11.4 baseline
- Host API 1.0.0, shared verifier and compiler contract. See docs/roadmap/M11.4.md and tools/api_contract.py.

## M11.3 baseline
- Keep the explicit --save-root and --save-app grants and SLB4 compatibility. See docs/roadmap/M11.3.md for storage and recovery limits.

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

