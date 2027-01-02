[Magyar](README.md) · **English**

[Sunless AI quick reference (Hungarian)](SUNLESS_AI_PROMPT.md)

# Sunless Engine · M20.11

Sunless is a programming language, compiler, virtual machine and game engine. The current focus is the engine. Native desktop development is paused at M18.9 RC1.

## Try the animation controller

Extract the combined x64 package and run the command for your platform from its root. Vanguard embeds its sprites and animations in one file.

~~~powershell
.\sunless.exe --threads 4 --allow console.write run examples/Vanguard.sun
~~~

~~~sh
chmod +x Sunless linux/sunless-linux
./Sunless --threads 4 --allow console.write run examples/Vanguard.sun
~~~

API 1.20.0 · SLB4. Use SetState to register clips, PlayState to request a transition, StepState to advance time and StateInfo to inspect playback. The example uses Idle, Walk, Run, Jump, Attack, Block, Hit and Death.

## What changed in M20?

### M20.11 · [Animated skill and particle effects](docs/roadmap/M20.11.md)

The [Arcana demo](examples/Arcana.sun) shows fire, ice, lightning, energy, dust, explosions, shockwaves and weapon trails. Run the commands above with examples/Arcana.sun. Use Skill with an SLS1 atlas, StepSkill to update world coordinates and DrawSkill to apply the camera offset. AttachSkill follows a bone at the actor’s original scale. Trails sample the swept segment every 16 ms and retain up to 24 points. Use SkillInfo to inspect particles and Release to free the instance. See --ai-guide skills.

### M20.10 · [Animation timeline and events](docs/roadmap/M20.10.md)

The [Impact demo](examples/Impact.sun) uses SLA1 cues to trigger a sound, a flash and a hit zone. Run it with the commands above using examples/Impact.sun. After StepState, drain PendingEvents with NextEvent. LastEvent returns the ID, timestamp, type or age. HitActive reports the current zone independently of the queue. Even a hit window that opens and closes between frames produces both events. Drain events before changing states, as a new state resets the cursor. See --ai-guide timeline.

### M20.9 · [SLA1 animation controller](docs/roadmap/M20.9.md)

Each character can switch between eight states. Priority and interruption rules determine which requests succeed. A new transition starts from the pose currently on screen.

[Vanguard.sun](examples/Vanguard.sun)

### M20.8 · [Embedded animation clips](docs/roadmap/M20.8.md)

Embed an SLA1 clip in a single .sun file. Characters share cached animation data but keep independent clocks. Query events between frames, even across multiple loops.

[Spellcast.sun](examples/Spellcast.sun)

### M20.7 · [2D skeletons](docs/roadmap/M20.7.md)

Attach sprites to bones. Child bones inherit their parent's movement, and the engine interpolates positions and angles between keys.

[Clockwork.sun](examples/Clockwork.sun)

### M20.6 · [Modular characters](docs/roadmap/M20.6.md)

Combine up to 32 independently positioned and layered parts. Swap clothing, weapons and limbs or change their animation frames.

[Wardrobe.sun](examples/Wardrobe.sun)

### M20.5 · [Sprite atlases](docs/roadmap/M20.5.md)

The engine builds an atlas from SLS1 frames. Each frame has its own duration and origin. Loop playback or hold the last frame.

[AtlasFlight.sun](examples/AtlasFlight.sun)

### M20.4 · [Pixel art](docs/roadmap/M20.4.md)

Define palettes, pixel rows, layers and reusable artwork templates.

[PixelFox.sun](examples/PixelFox.sun)

### M20.3 · [Parallel sprite generation](docs/roadmap/M20.3.md)

Generate SLS images in parallel, load them asynchronously and control preloading and streaming.

[SpriteStream.sun](examples/SpriteStream.sun)

### M20.2 · [Virtual sprites](docs/roadmap/M20.2.md)

Use `R.DefineSprite` and `R.OpenSprite` to share cached textures without distributing separate image files.

[VirtualSprite.sun](examples/VirtualSprite.sun)

### M20.1 · [SLS1 sprites](docs/roadmap/M20.1.md)

Describe a sprite in text. See the lantern example for a complete resource. Use sls-check to validate dimensions and work limits, and sls-rgba to export raw pixels.

[lantern.sls](examples/lantern.sls)

## What changed in M19?

### M19.18 · [M19 release and offline AI Help](docs/roadmap/M19.18.md)

Run `--ai-guide threads` for thread budgets and VM isolation. Check an extracted package with `python -B tools/check_m19.py --package` on Windows or `python3 -B tools/check_m19.py --package` on Linux.

[m19-api.md](docs/agent/m19-api.md)

### M19.17 · [Multithreaded demos](docs/roadmap/M19.17.md)

Four standalone programs demonstrate parallel computation, priority loading, tiled rendering and physics. Run `python tools/thread_demos.py --threads 4`.

### M19.16 · [Thread benchmarks](docs/roadmap/M19.16.md)

The offline suite records cold starts, loading, p95 frame time, peak memory and speedup. Compare runs on the same hardware.

[m19.16-windows.json](docs/benchmarks/m19.16-windows.json) · [m19.16-zorin-j4025.json](docs/benchmarks/m19.16-zorin-j4025.json)

### M19.15 · [Thread and resource profiling](docs/roadmap/M19.15.md)

Set `SUNLESS_PROFILE=json-v3` to inspect CPU use per thread, queue delays and resource consumption.

[ProfilerDemo.sun](examples/ProfilerDemo.sun) · [engine_profile.py](tools/engine_profile.py)

### M19.14 · [Animation and particles](docs/roadmap/M19.14.md)

The `std.console.motion` module processes batches of up to 4,096 animations and 16,384 particles.

[ParallelMotion.sun](examples/ParallelMotion.sun)

### M19.13 · [NPCs and navigation](docs/roadmap/M19.13.md)

Evaluate decisions and A* paths for up to 128 NPCs against a consistent map snapshot.

[ParallelNavigation.sun](examples/ParallelNavigation.sun)

### M19.12 · [Physics and collisions](docs/roadmap/M19.12.md)

Move independent 2D and 3D boxes against shared static obstacles. Measure with `vm-slices --bench-physics`.

[ParallelPhysics.sun](examples/ParallelPhysics.sun)

### M19.11 · [Lighting and shadows](docs/roadmap/M19.11.md)

Workers split the sunlight shadow map into strips and process point shadows by cube face. Run `vm-slices --bench-lighting`.

[LanternPass.sun](examples/LanternPass.sun)

### M19.10 · [3D rasterization](docs/roadmap/M19.10.md)

Prepare geometry and UVs in parallel and rasterize in 64 × 64 tiles. Run `vm-slices --bench-tiles3`. Use --single-thread for compatibility mode.

[TiledGates.sun](examples/TiledGates.sun)

### M19.9 · [2D rendering](docs/roadmap/M19.9.md)

Large draws use 64 × 64 tiles while preserving layer order and alpha blending. Run `vm-slices --bench-tiles`.

[TiledSky.sun](examples/TiledSky.sun)

### M19.8 · [Incremental loading](docs/roadmap/M19.8.md)

Choose when each request starts and its priority. Set a streaming budget for lazy loading and preloading.

[Streaming.sun](examples/Streaming.sun)

### M19.7 · [Asynchronous resources](docs/roadmap/M19.7.md)

Prepare textures, models and byte buffers in the background. Matching requests can share work.

[AsyncResources.sun](examples/AsyncResources.sun)

### M19.6 · [Single-file jobs](docs/roadmap/M19.6.md)

Use Job, Async, Parallel and Await for isolated I32 computations in one .sun program.

[ParallelDemo.sun](examples/ParallelDemo.sun)

### M19.5 · [Isolated VMs](docs/roadmap/M19.5.md)

Run a pure I32 function from a verified SLB module on 1–32 inputs using vm-batch. Each job has its own stack and limits.

[ParallelVm.sun](examples/ParallelVm.sun)

### M19.4 · [Synchronization](docs/roadmap/M19.4.md)

Native code supports ranked mutexes, atomic counters, bounded semaphores and reusable barriers.

[SyncDemo.c](examples/SyncDemo.c)

### M19.3 · [Scheduling](docs/roadmap/M19.3.md)

The scheduler tracks dependencies and three priority levels. Available workers pick up ready tasks from shared queues.

[JobDemo.c](examples/JobDemo.c)

### M19.2 · [Native workers](docs/roadmap/M19.2.md)

The Windows and Linux backends start workers on demand and reuse them across batches.

[PoolDemo.c](examples/PoolDemo.c)

### M19.1 · [CPU detection](docs/roadmap/M19.1.md)

Use `--cpu-info` to inspect available cores, logical processors and the selected budget. Choose automatic sizing or specify a count with `--threads`. Use `--threads 1` for single-threaded compatibility.

## What changed in M18?

### M18.9 · [Sunless Desktop RC1](docs/roadmap/M18.9.md)

Run `python3 Sunless-M18.9-RC1.pyz` to try the x86-64 UEFI images in QEMU. The default resolution is 1024 × 768. Use `--small` for the smaller image. Requires Python 3.10+, QEMU and OVMF. Use --verify for package integrity and --check-rc for three temporary-disk tests. Physical boot remains unverified.

### M18.8 · [Desktop tools](docs/roadmap/M18.8.md)

Press F11 for Notes, Calculator and eight-color Paint. Use Tab to switch tools.

### M18.7 · [Data exchange](docs/roadmap/M18.7.md)

With the desktop stopped, use `--import`, `--list` and `--export` to manage supported text, structured data and media files.

### M18.6 · [Offline application center](docs/roadmap/M18.6.md)

Press F10 to launch, focus or stop the four built-in applications.

### M18.5 · [Settings](docs/roadmap/M18.5.md)

Press F9 or select Settings to customize the desktop background and pointer.

### M18.4 · [Native file manager](docs/roadmap/M18.4.md)

Open Files with F8 to create and edit text. The desktop uses the virtual disk `.sunless/desktop-v1.raw`.

### M18.3 · [Desktop shell](docs/roadmap/M18.3.md)

Use F1 or the taskbar to launch Orbit, Ridge, Swatch and Pulse.

### M18.2 · [Process isolation](docs/roadmap/M18.2.md)

Each application runs in its own process with private memory and a drawing surface.

### M18.1 · [Compositor](docs/roadmap/M18.1.md)

Windows and the cursor have separate surfaces. The compositor updates affected regions.

### M18.0 · [Native desktop](docs/roadmap/M18.0.md)

Open up to four sample windows and manage their positions and focus.

## What changed in M17?

- **[M17.13 · Native Console RC](docs/roadmap/M17.13.md)** — Two offline profiles, parental PIN approval, time limits and Square Quest. Run `python3 Sunless-M17.13.pyz` with `--play` to play in QEMU. Physical J4025/UHD 600 validation remains open.

- **[M17.12 · Live system and installation](docs/roadmap/M17.12.md)** — Boot a read-only USB image. Use `--live` for temporary saves or `--install` to create a new virtual disk and test booting without USB. Existing images are preserved.

- **[M17.11 · Native audio](docs/roadmap/M17.11.md)** — QEMU PC speaker notifications are optional. Try `--show --sound 800 100`. Esc stops the tone.

- **[M17.10 · Native VM](docs/roadmap/M17.10.md)** — Run Sunless bytecode on the native platform.

- **[M17.9 · Hardware abstraction](docs/roadmap/M17.9.md)** — The HAL supplies platform services and the C runtime support needed by the VM.

- **[M17.8 · Scheduling and isolation](docs/roadmap/M17.8.md)** — Run tasks with hardware-enforced process isolation.

- **[M17.7 · Storage](docs/roadmap/M17.7.md)** — Access virtual block storage and the native filesystem.

- **[M17.6 · Device discovery](docs/roadmap/M17.6.md)** — Detect PCI and USB devices.

- **[M17.5 · Input](docs/roadmap/M17.5.md)** — Handle keyboard and mouse events in the kernel.

- **[M17.4 · Framebuffer](docs/roadmap/M17.4.md)** — Draw directly to the display surface.

- **[M17.3 · Interrupts and timers](docs/roadmap/M17.3.md)** — Handle hardware interrupts and clock ticks.

- **[M17.2 · Memory](docs/roadmap/M17.2.md)** — Manage physical pages and virtual address mappings.

- **[M17.1 · UEFI](docs/roadmap/M17.1.md)** — Boot the kernel in a virtual machine.

- **[M17.0 · Native foundations](docs/roadmap/M17.0.md)** — Define the boot contract and threat model for the native operating system. · [M17.0-threats.md](docs/roadmap/M17.0-threats.md) · [boot-v1.md](spec/native/boot-v1.md)

## What changed in M16?

- **[M16.7 · Combined x64 package](docs/roadmap/M16.7.md)** — Launch games from the shared sunapps directory with `sunlessapps.exe` on Windows or `./Sunless` on Linux. Beacon builds a virtual tower.slm model from embedded data. · [Beacon.sun](sunapps/Beacon.sun)

- **[M16.6 · OpenGL 3.3 Core Profile](docs/roadmap/M16.6.md)** — Windows defaults to `--renderer software`. Select `--renderer opengl` explicitly or use `--renderer auto` to allow software fallback.

- **[M16.5 · Expandable VM](docs/roadmap/M16.5.md)** — For trusted local games, `--vm-unlimited` removes the step limit and lets the object store and call stack grow. It can exhaust memory. Managed games retain their limits.

- **[M16.4 · Reference hardware](docs/roadmap/M16.4.md)** — The Celeron J4025 with UHD 600 met the timing and memory targets on Zorin OS 18.1. All 2,160 frames stayed within budget. · [M16.4.md](docs/roadmap/M16.4.md)

- **[M16.3 · Math Mage](docs/roadmap/M16.3.md)** — An educational reference game for the console.

- **[M16.2 · Parental controls](docs/roadmap/M16.2.md)** — Use child profiles, PIN approval, time budgets and offline policies.

- **[M16.1 · Offline library](docs/roadmap/M16.1.md)** — Install local packages and manage games and saves.

- **[M16.0 · Full-screen launcher](docs/roadmap/M16.0.md)** — Browse and start games from the console interface.

## What changed in M15?

- **[M15.5 · Local model benchmarks](docs/roadmap/M15.5.md)** — Compare code models on six tasks. Track successful builds and tests, repair attempts, unknown API names, latency and memory use. · [m15.5-qwen.json](docs/benchmarks/m15.5-qwen.json)

- **[M15.4 · Game generation](docs/roadmap/M15.4.md)** — Turn a natural-language request into a game, check it and review requested permissions.

- **[M15.3 · Automation](docs/roadmap/M15.3.md)** — Check, build, diagnose, test headlessly and package applications with structured diagnostics.

- **[M15.2 · Templates](docs/roadmap/M15.2.md)** — Start with a small tested game or desktop application. · [game](examples/templates/game) · [desktop](examples/templates/desktop)

- **[M15.1 · Task guides](docs/roadmap/M15.1.md)** — Load only the AI documentation relevant to the task. · [index.json](docs/agent/tasks/index.json)

- **[M15.0 · API catalog](docs/roadmap/M15.0.md)** — Machine-readable descriptions keep the compiler and runtime in sync. · [catalog.json](spec/api/catalog.json)

## What changed in M14?

- **[M14.0 · Unified input](docs/roadmap/M14.0.md)** — Bind actions to the keyboard, mouse and four XInput controllers. Detect taps, holds and releases. Read Unicode code points. · [InputDemo.sun](docs/roadmap/InputDemo.sun)

- **[M14.1 · Widgets](docs/roadmap/M14.1.md)** — Reuse text fields, buttons, lists and dialogs. · [WidgetDemo.sun](examples/engine/src/WidgetDemo.sun)

- **[M14.2 · Layout and accessibility](docs/roadmap/M14.2.md)** — Use automatic layout, focus management, controller navigation, themes and Hungarian characters.

- **[M14.3 · Application packages](docs/roadmap/M14.3.md)** — Bundle applications in a versioned Sunless format.

- **[M14.4 · Application lifecycle](docs/roadmap/M14.4.md)** — Install, start, suspend, resume, stop, update and remove apps.

- **[M14.5 · Data exchange](docs/roadmap/M14.5.md)** — Import and export text, images, audio and structured data with validation.

## What changed in M13?

- **[M13.0 · Game lifecycle](docs/roadmap/M13.0.md)** — GameLoop supports 30, 60 and 120 Hz. FixedGame reuses scheduling and replay. Run `make test-loop` or `mingw32-make test-loop`.

- **[M13.1 · Scenes](docs/roadmap/M13.1.md)** — Organize entities, components and transforms and switch between scenes.

- **[M13.2 · 2D collisions](docs/roadmap/M13.2.md)** — Work with triggers, tile maps and ray tests.

- **[M13.3 · 3D collisions](docs/roadmap/M13.3.md)** — Move characters over terrain and cast rays.

- **[M13.4 · Animation](docs/roadmap/M13.4.md)** — Animate sprites and transforms.

- **[M13.5 · Effects](docs/roadmap/M13.5.md)** — Build particle systems, magic circles and visual effects.

- **[M13.6 · Navigation](docs/roadmap/M13.6.md)** — Find deterministic paths with A*.

- **[M13.7 · Optional voxels](docs/roadmap/M13.7.md)** — Manage chunks, generate visible faces, merge surfaces with greedy meshing, interact with blocks and save changes.

## M11.1 through M12.5

- **[M11.1 · Graphics and windows](docs/roadmap/M11-architecture.md)** — Share drawing surfaces, 2D primitives, text rendering and window handling across platforms. The engine handles alpha blending.

- **[M11.2 · Interruptible VM](docs/roadmap/M11.2.md)** — Limit resources, interrupt lengthy native work and isolate processes.

- **[M11.3 · Save storage](docs/roadmap/M11.3.md)** — Separate applications, enforce aggregate quotas and recover interrupted file replacements. · [Visits.sun](docs/roadmap/Visits.sun)

- **[M11.4 · API versioning](docs/roadmap/M11.4.md)** — The compiler, runtime and bytecode verifier check compatibility.

- **[M12.0 · Performance baselines](docs/roadmap/M12.0.md)** — Reproduce measurements and compare them with recorded results. · [m12.0-windows.json](docs/benchmarks/m12.0-windows.json)

- **[M12.1 · Rendering quality](docs/roadmap/M12.1.md)** — Adjust 3D resolution, lighting and shadow profiles independently of UI scaling.

- **[M12.2 · Resource management](docs/roadmap/M12.2.md)** — Cache textures and models by handle and track lifetimes and memory quotas. · [Resources.sun](docs/roadmap/Resources.sun)

- **[M12.3 · Geometry](docs/roadmap/M12.3.md)** — Cull objects outside the view, index models and batch draws. · [Batch.sun](docs/roadmap/Batch.sun)

- **[M12.4 · Rasterization](docs/roadmap/M12.4.md)** — Use measured optimizations and optional SIMD acceleration.

- **[M12.5 · Regression testing](docs/roadmap/M12.5.md)** — Compare performance and check rendered images for changes.

## M11.0 · Sunless Apps

Start `sunlessapps.exe` from the extracted directory. In Star Catcher, press Space and catch five stars with the arrow keys. In Neon Arena, move with WASD, the arrows or a left-button drag. Benchmark_easy and Benchmark_heavy run 20-second fractal tests. Benchmark_long runs several scenes.

Copy a standalone .sun file with a public Main procedure into sunapps/. Press R to refresh, use arrows or click to select, C to check, Enter, double-click or 1–9 to launch, and Esc to quit. Optional Title and Description comments do not grant permissions.

**Only launch trusted code.** The launcher allows unlimited steps, graphics, console access and reads across sunapps/, without write access. See `error/log_YYYY-MM-DD.log` for details.

The default run and exec budget is 1,000,000 instructions. Use `--steps 0` to remove that limit or choose a positive 64-bit unsigned count. Memory, stack and file restrictions still apply. Do not combine this option with `--compiler-budget`.

With `fx [fs.read]`, std.fs.ListDir lists ordinary files in UTF-8 byte order, excluding links and directories. Use "." for the allowed root. Limits are 65,536 names and 8 MiB within VM memory. NameAt uses zero-based indices. Missing permissions produce SL-F002 and invalid paths or indices return Err.

```powershell
.\sunlessapps.exe
.\sunless.exe check sunapps\StarCatcher.sun
.\sunless.exe --steps 0 --allow console.write --allow-read sunapps run sunapps\StarCatcher.sun
```

## M10.5 · Point-light shadows

In AZARISZ 3D the altar, chest, player and moving spells cast separate shadows.

The sections below document earlier releases. Commands, dependencies and expected output refer to those versions.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
~~~

## M10.3 · UV textures

Dune patterns continue across terrain cells. Columns and arches use mapped textures.

## M10.3 · Mouse aiming and options

Move the mouse to turn and tilt the camera in AZARISZ 3D and Sanctum Terrain. The Options menu is in English.

## M10.1 · AZARISZ 3D

Explore desert ruins in a third-person action RPG. The turquoise altar replenishes resources once.

~~~powershell
.\sunless.exe check examples\engine3d\Azarisz3D.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine3d\Azarisz3D.sun
~~~

~~~powershell
.\sunless.exe build examples\engine3d\Azarisz3D.sun -o Azarisz3D.slb
.\sunless.exe --steps 0 --allow console.write exec Azarisz3D.slb NoMusic
~~~

## M10.0 · Sanctum Terrain

Follow the path beneath the arch and explore a 3D valley without combat.

~~~powershell
.\sunless.exe check examples\engine3d\SanctumTerrain.sun
.\sunless.exe --steps 0 --allow console.write run examples\engine3d\SanctumTerrain.sun
~~~

## M9.5 · AZARISZ

Explore three catacomb rooms separated by sliding doors in a first-person action RPG.

~~~powershell
.\sunless.exe check examples\engine2d\azarisz.sun
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\azarisz.sun
~~~

## M9.4 · Native drawing and AI guide

The Star Well example demonstrates Circle and Line in std.console.draw.

~~~sun
run trail:Unit := (D.Line [270 160 300 200 11955018] [] [])
run ball:Unit := (D.Circle [300 200 12 16766032] [] [])
~~~

~~~powershell
.\sunless.exe --ai-guide
.\sunless-vm.exe --ai-guide
~~~

~~~powershell
Get-Content -Raw -Encoding UTF8 .\SUNLESS_AI_PROMPT.md | Set-Clipboard
~~~

~~~powershell
.\sunless.exe check Game.sun
.\sunless.exe --steps 0 --allow console.write run Game.sun
~~~

## M9.3 · Daily error logs

On a nonzero exit, sunless.exe and sunless-vm.exe append a JSON record to the daily error log.

~~~powershell
.\sunless.exe check examples\hello\src\App.sun
.\sunless.exe run examples\hello\src\App.sun
Get-Content -Encoding UTF8 ".\error\log_$(Get-Date -Format yyyy-MM-dd).log" -Tail 1 | ConvertFrom-Json | Format-List
.\sunless.exe --allow console.write run examples\hello\src\App.sun
~~~

## M9.2b · Ember Vale

Face approaching enemies with your starting sword. Abilities fire automatically as you survive successive attacks.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\SurvivorDemo.sun
~~~

[SurvivorDemo.sun](examples/engine2d/SurvivorDemo.sun) · [engine_2d.md](docs/engine_2d.md)

## M9.1 · Orbit 09

Fight waves of drones and interceptors in a top-down space shooter. A boss appears every third wave.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d --allow-write examples\engine2d\save run examples\engine2d\ShooterDemo.sun
~~~

[ShooterDemo.sun](examples/engine2d/ShooterDemo.sun) · [engine_2d.md](docs/engine_2d.md)

## M8.11b · 2D and 2.5D

Two robots guard the station. Look south in the central room for the gold key.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\RaycasterDemo.sun
~~~

[RaycasterDemo.sun](examples/engine2d/RaycasterDemo.sun) · [engine_2d.md](docs/engine_2d.md)

## M8.10 · Nightfall

Collect nine crystals across three levels. Ride yellow platforms, jump over red guards and reach the glowing gate. Head left on level two. Press Space to start, jump or advance at a gate. Hold it to jump higher. Move with A/D or arrows. P pauses, M toggles sound, R restarts, Esc quits and F11 or Alt+Enter toggles full screen.

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\PlatformerDemo.sun
~~~

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\WorldDemo.sun
~~~

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\audio run examples\engine2d\AudioDemo.sun
~~~

~~~powershell
.\sunless.exe --steps 0 --allow console.write run examples\engine2d\Arena.sun
~~~

~~~powershell
.\sunless.exe --steps 0 --allow console.write --allow-read examples\engine2d\data run examples\engine2d\SpriteDemo.sun
~~~

~~~powershell
.\sunless.exe --allow console.write run demos\gdi\Pulse.sun
.\sunless.exe --allow console.write run examples\hello\src\App.sun
.\sunless.exe build examples\hello\src\App.sun -o hello.slb
.\sunless.exe verify hello.slb
.\sunless.exe --allow console.write exec hello.slb Main
~~~

[PlatformerDemo.sun](examples/engine2d/PlatformerDemo.sun) · [WorldDemo.sun](examples/engine2d/WorldDemo.sun) · [AudioDemo.sun](examples/engine2d/AudioDemo.sun) · [Arena.sun](examples/engine2d/Arena.sun) · [engine_2d.md](docs/engine_2d.md) · [SpriteDemo.sun](examples/engine2d/SpriteDemo.sun) · [windows.md](docs/human/windows.md)

## M6 · Sunless 0.7.0

The compiler builds itself from its own source. Compare the resulting bytecode with the supplied driver.

~~~sh
make
make selfhost
work=$(mktemp -d)
python3 tools/sunlessc.py examples/hello/src/App.sun "$work/hello.slb"
./sunless-vm --allow console.write exec "$work/hello.slb" Main
~~~

[Driver.sun](compiler_sun/Driver.sun) · [driver.slb](compiler_sun/driver.slb) · [M6.4b.md](docs/M6.4b.md)

## M6.4a · SLB4 generator

The compiler emits bytecode after validating the source.

[Driver.sun](compiler_sun/Driver.sun) · [M6.4a.md](docs/M6.4a.md)

## M6.3 · Semantic checks

Resolve references in the syntax tree and check types before generation.

~~~sh
make
./sunless verify compiler_sun/checker.slb
./sunless --steps 500000000 --allow-read examples exec compiler_sun/checker.slb Check m3.sun
python3 tests/m6_check.py
~~~

[Check.sun](compiler_sun/Check.sun) · [semantic.md](docs/human/semantic.md) · [M6.3.md](docs/M6.3.md) · [checker.json](docs/agent/checker.json) · [PROJECT_STATUS.md](PROJECT_STATUS.md) · [M6.md](docs/M6.md)

## M6.2 · Parser and AST

The parser turns lexer output into an abstract syntax tree.

~~~sh
make
./sunless verify compiler_sun/parser.slb
./sunless --steps 500000000 --allow-read examples/engine/src exec compiler_sun/parser.slb Parse App.sun false
python3 tests/m6_parser.py
~~~

[Parser.sun](compiler_sun/Parser.sun) · [Ast.sun](compiler_sun/Ast.sun) · [Graph.sun](compiler_sun/Graph.sun) · [parser.md](docs/human/parser.md) · [M6.2.md](docs/M6.2.md) · [parser.json](docs/agent/parser.json) · [M6.md](docs/M6.md)

## M6.1 · Lexer

Lexer.sun tokenizes source in Sunless itself.

~~~sh
make
./sunless --steps 500000000 --allow-read compiler_sun run compiler_sun/Driver.sun Lex Lexer.sun true
python3 tests/m6_lexer.py
~~~

[Lexer.sun](compiler_sun/Lexer.sun) · [Driver.sun](compiler_sun/Driver.sun) · [lexer.md](docs/human/lexer.md) · [lexer.json](docs/agent/lexer.json) · [M6.md](docs/M6.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## M6.0 · Compiler foundations

M5 ended at 0.5.8. The M6 plan divides compiler development into four stages.

~~~sh
make
./sunless run examples/bootstrap/Tokens.sun ScanProbe 10000 9999
mkdir -p .tmp
out=$(mktemp -d .tmp/output.XXXXXX)
./sunless --allow-write "$out" run examples/bootstrap/Output.sun SavePair pair.bin 0 255
~~~

[M6.md](docs/M6.md) · [bootstrap.md](docs/human/bootstrap.md) · [SECURITY.md](SECURITY.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## M5.8 · Frame stepping

Rolling.Step updates the simulation with one new input.

~~~sh
make
./sunless run examples/engine/src/App.sun StepFrames 1 7 false 0 0
./sunless run examples/engine/src/App.sun StepFrames 2 8 true 1 1
python3 tools/regress.py examples/engine/step.json examples/engine/src/App.sun --report-version 3
~~~

[step.md](docs/human/step.md) · [step-results.md](docs/human/step-results.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## M5.7 · Rolling history

Rolling updates its history in three-step intervals.

~~~sh
make
./sunless run examples/engine/src/App.sun RollingFrames 1 4 false 0 0
./sunless run examples/engine/src/App.sun RollingFrames 2 7 true 0 1
python3 tools/regress.py examples/engine/rolling.json examples/engine/src/App.sun --report-version 3
~~~

[rolling.md](docs/human/rolling.md) · [rolling-results.md](docs/human/rolling-results.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## M5.6 · Chained recordings

Replay joins two recordings of three steps each.

~~~sh
make
./sunless run examples/engine/src/App.sun ChainFrames 2 2 0.5  1 0.5 0 1 1 0.5  1 0.5 0 1 2 0.5
python3 tools/regress.py examples/engine/chain.json examples/engine/src/App.sun --report-version 3
~~~

[chain.md](docs/human/chain.md) · [chain-results.md](docs/human/chain-results.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## M5.5 · Rollback and resimulation

Replay.Rollback selects a saved state and runs the simulation forward again.

~~~sh
make
./sunless run examples/engine/src/App.sun RollbackFrames 1  1 0.5 0 1 1 0.5  4 1 2 0.5 1 0.5
python3 tools/regress.py examples/engine/rollback.json examples/engine/src/App.sun --report-version 3
~~~

[rollback.md](docs/human/rollback.md) · [rollback-results.md](docs/human/rollback-results.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## M5.4 · Deterministic replay

Reproduce three consecutive frames from recorded inputs.

~~~sh
make
./sunless run examples/engine/src/App.sun ReplayFrames 1 0.5 0 1 1 0.5
./sunless run examples/engine/src/App.sun CompareReplay 0 1 0 2 1 1 0 2 0 1 1 1
python3 tools/regress.py examples/engine/replay.json examples/engine/src/App.sun --report-version 3
~~~

[replay.md](docs/human/replay.md) · [replay-results.md](docs/human/replay-results.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## M5.3 · Single-thread scheduler

Detect cycles and unordered writes before advancing the clock. The example runs 2 → 1 → 3 and reaches (13, 1).

~~~sh
make
./sunless run examples/engine/src/App.sun PlanFrame 1 2 3 -1 1 0
./sunless run examples/engine/src/App.sun RunFrame 1 2 3 -1 1 0 false 0.5
python3 tools/regress.py examples/engine/scheduler.json examples/engine/src/App.sun --report-version 3
~~~

[scheduler.md](docs/human/scheduler.md) · [scheduler-results.md](docs/human/scheduler-results.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## M5.2 · Components

Manage components separately from entity lifetimes.

~~~sh
make
./sunless run examples/engine/src/App.sun Filter true true false 0.5
./sunless run examples/engine/src/App.sun Reuse
python3 tools/regress.py examples/engine/components.json examples/engine/src/App.sun --report-version 3
~~~

[components.md](docs/human/components.md) · [components-results.md](docs/human/components-results.md)

## M5.1 · Entity lifecycle

Create and remove entities in a two-slot example.

~~~sh
make
./sunless run examples/engine/src/App.sun Lifecycle false 0.5
./sunless run examples/engine/src/App.sun Recycle 1000
python3 tools/regress.py examples/engine/entities.json examples/engine/src/App.sun --report-version 3
~~~

[entities.md](docs/human/entities.md) · [entities-results.md](docs/human/entities-results.md)

## M5.0 · Headless simulation

Update a game world independently of rendering.

~~~sh
make
./sunless run examples/engine/src/App.sun Resume
python3 tools/regress.py examples/engine/suite.json examples/engine/src/App.sun --report-version 3
~~~

[M4-close.md](docs/M4-close.md) · [engine.md](docs/human/engine.md) · [engine-results.md](docs/human/engine-results.md)

## M4.23 · Verified source maps

Use build-map and locate.py to connect bytecode locations to source.

[source-map.md](docs/human/source-map.md)

## M4.22 · Structured call traces

Inspect the call chain in profiles and regression reports.

~~~sh
make
python3 tools/regress.py examples/trace/suite.json examples/trace/Ratio.sun --report-version 3
python3 tools/regress.py examples/trace/suite.json examples/trace/Guard.sun --report-version 3
~~~

[trace.md](docs/human/trace.md) · [trace-example.md](docs/human/trace-example.md)

## M4.21 · Output diagnostics

Inspect output differences in regression reports.

~~~sh
make
python3 tools/regress.py examples/diagnostics/suite.json examples/diagnostics/Typo.sun --baseline examples/diagnostics/Reference.sun --console --show-diff
~~~

[diagnostics.md](docs/human/diagnostics.md) · [diagnostic-example.md](docs/human/diagnostic-example.md)

## M4.20 · Multiple inputs

Run regression checks for each input in a suite.

~~~sh
make
python3 tools/regress.py examples/compare/suite.json examples/compare/after.sun --baseline examples/compare/before.sun
~~~

[regress.md](docs/human/regress.md) · [regress-results.md](docs/human/regress-results.md)

## M4.19 · Comparing programs

Run two versions with identical inputs and compare results.

~~~sh
make
python3 tools/compare.py examples/compare/before.sun examples/compare/after.sun Score 7
~~~

[compare.md](docs/human/compare.md) · [compare-results.md](docs/human/compare-results.md)

## M4.18 · VM profiling

Inspect overall and per-operation execution costs.

~~~sh
SUNLESS_PROFILE=json ./sunless --allow-read examples/resource/data run examples/resource/src/App.sun SampleBalanced grid.slas 1 2 0 2
~~~

[profile.md](docs/human/profile.md) · [profile-rows.md](docs/human/profile-rows.md)

## M4.15–17 · RGBA8 sampling

Rows reads complete rows, segments or three colors. SampleAdaptive combines adjacent pixels while preserving request order. SampleBalanced bridges small gaps to reduce reads, requesting at most 64 bytes for three colors.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read data exec "$file" ReadRow grid.slas 0
  "$SL" --allow-read data exec "$file" ReadSpan grid.slas 1 1 2
  "$SL" --allow-read data exec "$file" SampleRow grid.slas 1 2 0 1
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" SampleAdaptive grid.slas 1 2 0 2
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" SampleBalanced grid.slas 1 2 0 2
)
~~~

[balanced.md](docs/human/balanced.md) · [batch.md](docs/human/batch.md) · [Rows.sun](examples/resource/src/Rows.sun) · [rows.md](docs/human/rows.md)

## M4.14 · Partial texture reads

Use Partial to read selected texture data.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read data exec "$file" FileSize grid.slas
  "$SL" --allow-read data exec "$file" TextureInfo grid.slas
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" SamplePartial grid.slas 1 1
)
~~~

[Partial.sun](examples/resource/src/Partial.sun) · [App.sun](examples/resource/src/App.sun) · [partial.md](docs/human/partial.md) · [partial.json](docs/agent/partial.json) · [bench-partial.json](docs/bench-partial.json)

## M4.13 · File ranges

Use std.fs.ReadRange to request a byte range.

~~~sh
SL="$PWD/sunless"
(
  cd examples/assets
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read ../resource/data exec "$file" Range grid.slas 16 12
  "$SL" --allow-read ../resource/data exec "$file" Range grid.slas 44 4
)
~~~

[App.sun](examples/assets/src/App.sun) · [ranges.md](docs/human/ranges.md) · [ranges.json](docs/agent/ranges.json) · [bench-range.json](docs/bench-range.json)

## M4.12 · Direct reads

The runtime implements direct reads behind the existing std.fs.ReadAll interface.

~~~sh
SUNLESS_PROFILE=1 SUNLESS_AUDIT=1 ./sunless --allow-read examples/assets/data run examples/assets/src/Assets.sun Size sample.bin
~~~

[direct-read.md](docs/human/direct-read.md) · [files.json](docs/agent/files.json) · [bench-read.json](docs/bench-read.json)

## ByteView

Use std.view to access read-only byte ranges.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" Sample grid.slas 1 1
  SUNLESS_PROFILE=1 "$SL" --allow-read data exec "$file" SampleOwned grid.slas 1 1
)
~~~

[App.sun](examples/resource/src/App.sun) · [views.md](docs/human/views.md) · [views.json](docs/agent/views.json) · [bench-views.json](docs/bench-views.json)

## RGBA8 textures

The Texture module interprets raw RGBA8 data.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read data exec "$file" LoadTexture grid.slas
  "$SL" --allow-read data exec "$file" Sample grid.slas 1 1
)
~~~

[Texture.sun](examples/resource/src/Texture.sun) · [App.sun](examples/resource/src/App.sun) · [texture.md](docs/human/texture.md) · [texture.json](docs/agent/texture.json) · [rgba8-v1.json](spec/formats/rgba8-v1.json)

## Typed assets

Asset.Load reads an SLAS file and returns a typed result.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" --allow-read data exec "$file" Load sample.slas
  "$SL" --allow-read data exec "$file" ReadPayload sample.slas
  "$SL" --allow-read data exec "$file" Load missing.slas
)
~~~

[Asset.sun](examples/resource/src/Asset.sun) · [App.sun](examples/resource/src/App.sun) · [loading.md](docs/human/loading.md) · [loading.json](docs/agent/loading.json)

## Generic variants

StateDemo uses three states to demonstrate variant handling.

~~~sh
SL="$PWD/sunless"
(
  cd examples/variants
  "$SL" check
  "$SL" run
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" exec "$file" Texture 0
  "$SL" exec "$file" Texture 1
  "$SL" exec "$file" Texture 404
  "$SL" exec "$file" Width 1
)
~~~

[App.sun](examples/variants/src/App.sun) · [Loading.sun](examples/variants/src/Loading.sun) · [variants.md](docs/human/variants.md) · [variants.json](docs/agent/variants.json) · [m4-variants.ebnf](spec/grammar/m4-variants.ebnf)

## Generic records

RecordDemo reuses a generic vector type.

~~~sh
SL="$PWD/sunless"
(
  cd examples/records
  "$SL" check
  "$SL" run
  file=$("$SL" build)
  "$SL" verify "$file"
  "$SL" exec "$file" Translate 1.5,2,-1 2.5,-4,0.5
  "$SL" exec "$file" Endpoints 1,2,3 4,5,6
  "$SL" exec "$file" Labels nap hold
)
~~~

[App.sun](examples/records/src/App.sun) · [records.md](docs/human/records.md) · [records.json](docs/agent/records.json) · [m4-records.ebnf](spec/grammar/m4-records.ebnf)

## Generic operations

Utility demonstrates operations parameterized by type.

~~~sh
SL="$PWD/sunless"
(
  cd examples/generic
  "$SL" check
  "$SL" describe src/App.sun Utility.Twice
  "$SL" run
  file=$("$SL" build)
  "$SL" exec "$file" Score 7
  "$SL" exec "$file" Move 1,2 8,9 true
)
~~~

[Utility.sun](examples/generic/src/Utility.sun) · [App.sun](examples/generic/src/App.sun) · [generics.md](docs/human/generics.md) · [generics.json](docs/agent/generics.json) · [m4-generics.ebnf](spec/grammar/m4-generics.ebnf)

## Binary parsing

Resource.sun interprets binary input.

~~~sh
SL="$PWD/sunless"
(
  cd examples/resource
  "$SL" --allow-read data run src/Resource.sun Inspect sample.slas
  "$SL" --allow-read data --allow console.write run
)
~~~

[Resource.sun](examples/resource/src/Resource.sun) · [bytes.md](docs/human/bytes.md) · [bytes.json](docs/agent/bytes.json) · [slas-v1.json](spec/formats/slas-v1.json)

## Binary resources

AssetProbe reads an eight-byte sample file.

~~~sh
SL="$PWD/sunless"
(
  cd examples/assets
  "$SL" --allow-read data --allow console.write run
  "$SL" --allow-read data run src/Assets.sun Load sample.bin 8
)
~~~

[files.md](docs/human/files.md) · [files.json](docs/agent/files.json) · [slb4.md](spec/bytecode/slb4.md)

## Console, text and effects

Run the hello project with explicit console access.

~~~sh
SL="$PWD/sunless"
(
  cd examples/hello
  "$SL" check
  "$SL" --allow console.write run
)
~~~

[effects.md](docs/human/effects.md) · [effects.json](docs/agent/effects.json) · [slb3.md](spec/bytecode/slb3.md)

## Local projects

Use the project guide and machine-readable description to configure a local build.

~~~sh
SL="$PWD/sunless"
(
  cd examples/project
  "$SL" check
  "$SL" project --json
  "$SL" build
  "$SL" run
  echo "$?"
)
~~~

[project.md](docs/human/project.md) · [project.json](docs/agent/project.json)

## Multiple source files

The Game example separates its logic across four files.

~~~sh
./sunless check4 examples/project/Game.sun
./sunless graph examples/project/Game.sun
./sunless exec examples/project/Game.slb Step 0.5 10,20,30 4,-2,6
~~~

[Game.sun](examples/project/Game.sun) · [modules.md](docs/human/modules.md) · [modules.json](docs/agent/modules.json)

## Saved programs

SLB2 contains stack instructions, compound types, constants and pattern data. Execution requires the VM but no source directory. The same command accepts SLB1.

## Linux x86-64 · Historical SLB2 example

The original 0.6.1 example returns OK SLB2, position (12, 19, 33), an Err with “hiányzó adat” (missing data) and 120. Build refuses to overwrite an existing file.

~~~sh
./sunless --version
./sunless verify examples/m3.slb
./sunless exec examples/m3.slb Integrate 0.5 4,-2,6 10,20,30
./sunless exec examples/m3.slb Checked false
./sunless exec examples/m2.slb Factorial 5
~~~

~~~sh
./sunless build examples/m3.sun sajat.slb
./sunless exec sajat.slb Default true
~~~

[slb2.md](spec/bytecode/slb2.md) · [SLB2-plan.md](docs/SLB2-plan.md) · [test-results.txt](docs/test-results.txt)

## M3 source profile

Records, tagged unions, floating-point values, Text, ownership transfer and error propagation are available in this profile.

## 3D example

Expect (12, 19, 33) and a missing-data error. Direct execution and saved modules use the same stack machine.

~~~sh
./sunless --version
./sunless check3 examples/m3.sun
./sunless run examples/m3.sun Integrate 0.5 4,-2,6 10,20,30
./sunless run examples/m3.sun Checked false
~~~

[m3.md](docs/human/m3.md) · [m3.json](docs/agent/m3.json) · [M3.md](docs/M3.md) · [PROJECT_STATUS.md](PROJECT_STATUS.md)

## M2 compatibility

The C17 compiler translates the M2 subset to SLB1 and can run source or saved modules.

## First run

The first example returns 18 and factorial returns 120. The supplied m2.slb was compiled from m2.sun.

~~~sh
./sunless run examples/motion.sun Advance 10 4 2
./sunless check2 examples/m2.sun
./sunless exec examples/m2.slb Factorial 5
~~~

[run.md](docs/human/run.md) · [format.md](spec/bytecode/format.md) · [run.json](docs/agent/run.json)

## Linux x86-64 · Building the early toolchain

The Debian binary requires glibc and libcrypto.so.3. Rebuild on other systems with C17, make and OpenSSL headers. Tests and editing tools need Python 3.9+ and jsonschema 4.18+. Debian packages include build-essential, libssl-dev, python3 and python3-jsonschema. The negative argument check intentionally exits with code 1 because Advance expects I32 rather than Bool. Save edits to a separate file.

~~~sh
make clean
make
./sunless --version
./sunless check examples/motion.sun
./sunless check --ast examples/motion.sun
make test
~~~

~~~sh
./sunless check --json tests/negative/argument.sun
~~~

~~~sh
python3 tools/edit.py examples/motion.sun examples/edit.json > preview.sun
./sunless check preview.sun
~~~

## Further reading

Explore project status, the language specification, grammar, check contracts, test results, contribution guidelines and license.

[PROJECT_STATUS.md](PROJECT_STATUS.md) · [language.md](spec/language.md) · [m1.ebnf](spec/grammar/m1.ebnf) · [check.md](docs/human/check.md) · [check.json](docs/agent/check.json) · [M1.md](docs/M1.md) · [0001.md](docs/decisions/0001.md) · [test-results.txt](docs/test-results.txt) · [CONTRIBUTING.md](CONTRIBUTING.md) · [LICENSE](LICENSE)
