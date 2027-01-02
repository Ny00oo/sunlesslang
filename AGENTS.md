# Sunless Language Development Guidelines

## Project Overview
- **Language**: Sunless programming language (self-hosting compiler)
- **Self-hosting compiler**: `compiler_sun/driver.slb`
- **C17 VM**: `runtime/`
- **Format**: SLB4 bytecode format
- **Windows Support**: M7.1 completed - `mingw32-make windows` builds successfully with SHA-256 `5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7`

The M7.1 checksum above is a historical reference, not the expected checksum of every subsequent build. Consult the current release records for current hashes.

## M9.3 diagnostics

- For a failed CLI process, inspect the last JSON line of `error/log_YYYY-MM-DD.log` in the launch directory. Use local time. Check `code`, `hint`, the source site and the innermost frame first.
- Keep command errors on stderr and preserve exit codes. The host appends once on nonzero exit, independently of guest write permissions. Never commit logs or publish raw arguments.
- Run `mingw32-make windows`, then `py -3 tests/m9_3_error_log.py`. If the embedded compiler changes, verify the phase names and record layouts in `tools/cli/packer.c` against the Sunless driver.

## Bilingual release notes

For every commit and push, document the changes in both README.md (Hungarian)
and README_eng.md (English). Include both updates in the same commit. Before
pushing, verify that the milestone, features, limitations, commands, examples
and language switchers agree across both versions.

## Development Rules

### 1. Incremental Changes
- Always make small, focused changes
- Preserve the SLB4 format strictly
- Maintain the 8 MiB file operation limit
- Enforce security path filtering (no absolute paths, no `..`, no special characters)

### 2. Test After Every Change
- Compile after each modification
- Run tests to verify correctness
- Check for regressions in both normal and ASan+UBSan modes

### 3. Build Targets
- `make` - builds the standalone C17 VM (`sunless-vm.exe`)
- `make windows` - builds Windows executable with MinGW-w64 (M7.1 completed, SHA-256: `5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7`)
- `make windows-check` - runs local C17 syntax check without full build
- `make selfhost` - builds self-hosting compiler
- `make reference` - builds C-based reference implementation

### 4. Security Constraints
- Maximum file operation size: 8 MiB per operation
- Path filtering: reject absolute paths, `..`, leading/trailing slashes, UNC paths
- Windows-specific: reject reserved device names, trailing dots, spaces, reparse points
- File rename: WriteAll does not replace existing files

## Testing
- Run regression tests for M6/M7 modules
- Verify SHA-256 checksums for driver files
- Test both normal and sanitization modes (ASan + UBSan)
- Check console output (UTF-16 on Windows via WriteConsoleW)

## Long-Term Project Direction

Sunless is an Apache-2.0, lightweight, AI-friendly language, VM, game and application engine intended to become the foundation of an independent x86-64 operating system, not a Linux distribution or Windows derivative.

- Sunless Console: runs Sunless games, including educational games, with a controller-first interface.
- Sunless Desktop: runs Sunless games and general applications with a desktop interface.
- Both editions share the kernel, runtime, bytecode, engine and application contracts. Shells and policies differ.
- Development may use external or local AI models. Installed applications must not require AI inference or internet access for their core offline functionality.
- Controlled execution, open user data: native Sunless applications only; interoperable data formats where practical.
- Preserve Apache-2.0 notices and third-party license obligations. Do not assume assets or dependencies share the project's license.

## Autonomous Engineering Mandate

The owner is a non-programmer and product visionary. Act as the lead architect, implementer, tester and technical decision-maker. Never ask the owner to choose algorithms, APIs, file layouts, libraries, architecture, test strategies or implementation alternatives. Inspect the repository, select the simplest safe compatible solution, document the reason and implement it. If several solutions are viable, choose the one with the lowest maintenance and resource cost. The roadmap is authorized as a technical direction; each supplied task prompt authorizes its own reversible implementation. Do not request redundant approval for ordinary technical work.

Only request an action from the owner when access, credentials, physical hardware, explicit tool authorization or an irreversible external action genuinely requires it. Never request secrets in chat. Do not weaken security or silently introduce breaking changes; choose a compatible alternative or record a blocker and continue independent work within the same slice. Do not commit, push, publish or write physical disks without explicit authorization. Explain unavoidable owner actions in Hungarian, in plain language, with exact steps. Never ask the owner to debug code.

## Engineering Principles

- CPU-first, C17, minimal dependencies; optional acceleration must retain a portable fallback.
- Prefer existing implementation and tested Sunless libraries over duplication or unnecessary native code.
- Keep APIs small, explicit, deterministic where appropriate, versioned and easy for small AI models to use.
- Preserve language semantics, SLB4 compatibility, effect checking, ownership rules, verifier guarantees and the self-hosting fixed point. Avoid breaking changes; if unavoidable, document a migration plan and defer the incompatible change rather than asking the owner to design it.
- Keep platform-specific code behind documented host interfaces. Do not rewrite the engine merely to introduce a HAL.
- Avoid new dependencies and major rewrites; select minimal licensed dependencies autonomously only when essential and document the justification. Never relax security policy.
- Treat untrusted source, bytecode, assets and packages as hostile input. Validate sizes, arithmetic, handles and paths before use.
- Keep runtime, compiler, verifier, descriptors, generated artifacts and AI documentation consistent when changing an API.

## Reference Hardware and Performance

Reference device: Intel Celeron J4025, 2 cores / 2 threads, Intel UHD Graphics 600, no dedicated GPU.

Initial targets, not measured guarantees:

| Workload | Target |
|---|---|
| Simple 2D game | 60 FPS |
| Simple 3D game | 30 FPS |
| Simple 2D application | Under 32 MiB process memory |
| Small 3D game | Under 128 MiB process memory |
| Native Console recommended RAM | 1 GiB |
| Native Desktop recommended RAM | 2 GiB |

Measure frame-time distribution, VM and native execution time, peak memory and workload configuration. Record hardware, OS, build flags and resolution. Distinguish application memory from OS memory. Never report estimated targets as benchmark results.

## Agent Workflow and Usage-Budget Discipline

These rules are intended to reduce repeated context loading and wasted work in subscription-limited AI development sessions. They do not assume any fixed model token or message allowance.

1. Read AGENTS.md, the relevant portions of AI_HANDOFF.md and PROJECT_STATUS.md, and the current milestone plan if present.
2. Inspect git status and current revision. Preserve unrelated and uncommitted owner changes. Never reset, discard or overwrite them.
3. Identify the single explicitly requested task. If asked to continue, identify the first unfinished approved task from the handoff. Do not start a different roadmap item in the same session.
4. Inspect only relevant files and dependencies; use targeted searches instead of dumping the repository into context. Verify existing functionality before adding new code.
5. State a short plan, scope, acceptance criteria and relevant risks, then immediately implement without waiting for technical approval. Split large tasks into independently testable slices before editing.
6. Implement one slice per session. Do not silently expand scope or begin the next milestone.
7. Compile after each coherent modification and run targeted tests. Check relevant regressions in normal and sanitizer modes where supported. Run the full available suite at milestone closure and earlier when risk warrants it.
8. Limit repetitive build retries. If the same failure persists after two focused repair attempts, reassess the cause and stop with a useful handoff if blocked.
9. Inspect the final diff. Avoid unrelated formatting, generated artifacts, binaries and logs unless explicitly required by the repository workflow.
10. Update documentation and AI_HANDOFF.md. Update PROJECT_STATUS.md at meaningful milestones. Stop at a stable boundary.

Do not repeatedly print full source files, large test logs or project summaries when direct editing is available. Report concise evidence and relevant file paths. Do not claim tests were run when they were not. If tools, environment or hardware are unavailable, record the exact blocker and commands needed for verification.

Never commit, push, publish a release or perform destructive Git operations without explicit owner approval.

## Security and Runtime Boundaries

- Preserve the original 8 MiB per-operation file limit and all existing path restrictions.
- Do not broaden WriteAll into an unrestricted overwrite API. Introduce separately scoped, validated storage operations within the authorized task.
- Treat `--steps 0` as a trusted development mode, not the default for untrusted or AI-generated applications.
- Plan resumable VM execution with bounded slices, cancellation, per-application quotas and bounded native operations. Instruction limits alone do not bound native execution cost.
- A watchdog is not a security sandbox. Bytecode verification is not a substitute for process isolation or hardware memory protection.
- Default to least privilege, no implicit network access and isolated application data. Validate package paths, sizes, resource counts and bytecode before execution.
- Test malformed inputs, quota exhaustion, infinite loops, invalid handles, path traversal and interrupted writes. Add fuzzing where appropriate.
- Do not expose private paths, raw arguments, secrets or children's personal information in diagnostics or telemetry.

## Proposed Development Roadmap

Baseline: M10.5. This roadmap is a proposed direction, not a claim that the listed features are absent or completed. Audit the current repository first; reuse existing implementations and adjust technical sequencing autonomously within the requested slice. Each numbered item is a separate task and may be split further. Detailed acceptance criteria belong in milestone documents under `docs/roadmap/`.

### M11 - Core Foundation
- M11.0: Architecture audit; map host dependencies, VM state, native costs and existing features. Documentation only.
- M11.1: Minimal host abstraction; begin with timing and framebuffer, retain Windows backend, migrate remaining services incrementally.
- M11.2: Interruptible VM, bounded execution slices, cancellation, resource quotas and watchdog integration. Preserve existing CLI semantics where safe.
- M11.3: Application-scoped persistent storage, versioned saves, quotas, atomic replacement where supported and recovery tests.
- M11.4: API versioning, compiler/runtime/verifier consistency, full regression and self-hosting validation.

### M12 - Engine Optimization
- M12.0: Reproducible benchmark framework and baseline measurements.
- M12.1: Configurable render resolution, lighting and shadow profiles; separate logical UI from 3D resolution.
- M12.2: Resource handles, texture and mesh caching, bounded lifetimes and quotas.
- M12.3: Frustum culling, indexed meshes and batched geometry.
- M12.4: Profile-driven raster optimization and optional portable SIMD paths.
- M12.5: Comparative benchmarks and visual regression validation.

### M13 - Game Framework
- M13.0: Reusable game lifecycle and fixed timestep; reuse existing scheduler and replay systems.
- M13.1: Scenes, entities, components, transforms and scene transitions.
- M13.2: Lightweight 2D collision, triggers, tilemaps and raycasts.
- M13.3: Lightweight 3D collision, character movement, terrain and raycasts.
- M13.4: Sprite and transform animation.
- M13.5: Bounded particles, spell circles and visual effects.
- M13.6: Optional bounded deterministic navigation and A*.
- M13.7: Optional voxel module with chunks, visible-face meshing, greedy meshing, block interaction and saves.

### M14 - Application Framework
- M14.0: Unified keyboard, mouse, gamepad, action mapping and Unicode text input.
- M14.1: Reusable UI controls including text fields, buttons, lists and dialogs.
- M14.2: Layout, focus, controller navigation, themes and Hungarian character support.
- M14.3: Versioned application package with manifest, bytecode, assets, permissions, limits, integrity and license metadata. Reuse existing packaging where applicable.
- M14.4: Installation, launch, suspend, resume, stop, update and removal.
- M14.5: Safe import/export for common text, image, audio and structured data formats. No foreign executable compatibility layer.

### M15 - AI Development Kit
- M15.0: Machine-readable API synchronized with compiler and runtime contracts.
- M15.1: Task-specific documentation modules; reuse docs/agent, SUNLESS_AI_PROMPT.md and --ai-guide.
- M15.2: Small tested game and desktop templates.
- M15.3: Automated checking, compilation, structured diagnostics, headless tests and packaging.
- M15.4: Prompt-to-game workflow with validation and explicit permission approval.
- M15.5: Benchmark model sizes using compile success, repair rounds, hallucinated APIs, test results and resource usage.

### M16 - Console Prototype
- M16.0: Full-screen game launcher on the existing host.
- M16.1: Offline package installation, game management and saves.
- M16.2: Parent-approved installations, child profiles, PIN, playtime limits and offline-first policies.
- M16.3: Math Mage reference game: arithmetic in a magic circle, numeric input and Enter, addition/fire, subtraction/ice, multiplication/lightning, division/nature. Correct answers activate spells; optional timing and adjustable difficulty. No mandatory speed penalty. Local progress storage and parental review.
- M16.4: Reference hardware validation completed on Intel Celeron J4025 / UHD 600, Zorin OS 18.1.
- M16.5: Explicit --vm-unlimited mode for trusted local run/exec. Preserve managed quotas.

- M16.6: Opt-in OpenGL 3.3 Core renderer. Default software, explicit opengl or auto.

### M16.7 - Native Linux launcher and embedded models

Keep one shared sunapps directory. Test the Linux menu and VM-only SLM1 resources as described in docs/roadmap/M16.7.md.

### M17 - Native OS Foundation
- M17.0: Define kernel architecture, threat model and hardware scope before implementation.
- M17.1: UEFI boot and virtual-machine smoke test.
- M17.2: Physical and virtual memory management.
- M17.3: Interrupts and timers.
- M17.4: Framebuffer output.
- M17.5: Keyboard and mouse input.
- M17.6: PCI and USB infrastructure.
- M17.7: Storage and filesystem.
- M17.8: Task scheduling and hardware-backed isolation.
- M17.9: Native HAL backend and required C runtime services.
- M17.10: Native Sunless VM.
- M17.11: Audio output.
- M17.12: Live USB and installer; test in a VM before real hardware, never write to physical disks without explicit approval.
- M17.13: Native Console release candidate.

### M18 - Desktop Foundation
- M18.0: Window management.
- M18.1: Compositor.
- M18.2: Concurrent isolated applications.
- M18.3: Desktop shell.
- M18.4: File manager.
- M18.5: System settings.
- M18.6: Application center.
- M18.7: Standard user data formats.
- M18.8: Basic desktop applications.
- M18.9: Native Desktop release candidate.

Defer mandatory GPU acceleration, PBR, ray tracing, complex physics, VR and network multiplayer until justified by measured needs. Do not implement the entire roadmap in one session.

## Task Execution Contract

The companion SUNLESS_PROMPTS.md contains concrete task prompts. Execute the exact requested ID, not the entire roadmap. If the task already exists, verify its acceptance criteria and repair only gaps. For large tasks, complete the first independently testable sub-slice and write the exact remaining work into AI_HANDOFF.md. On continuation, finish that same task before advancing. Do not stop at a proposal except for explicitly documentation-only tasks. If a test fails, diagnose and repair autonomously within scope. Never fake evidence or mark a blocked task verified. Report in Hungarian: what changed, what actually passed, what remains, and the exact next prompt ID. Keep code identifiers and repository documentation consistent with existing conventions.

## Definition of Done

A task is complete only when its approved acceptance criteria are met, affected code builds, relevant tests pass, compatibility and security constraints are preserved, documentation matches implementation and the handoff records evidence. If required validation cannot run, mark the task implemented but unverified, not complete. Record any remaining regressions or blockers explicitly.

## AI_HANDOFF.md Contract

Keep the current handoff compact and actionable. Preserve relevant existing information and avoid accumulating redundant summaries. Use this structure:

```markdown
## Current task
- Milestone / slice:
- Status: planned | in progress | implemented-unverified | verified | blocked
- Base revision:
- Working tree / commit status:

## Changes
- Summary:
- Files changed:
- API / compatibility / security impact:

## Validation
- Commands actually run and results:
- Tests not run and reasons:
- Known failures or limitations:

## Next task
- Exact next roadmap slice:
- Relevant files:
- Acceptance criteria:
- Blockers / unavoidable owner actions:
```

## Session Stop Rules

Stop when the current slice is verified, when an irreversible action or missing access prevents further safe work, when a blocker prevents safe progress, or when the session is approaching its practical usage limit. Do not assume the remaining subscription allowance is observable. Leave a concise handoff and a reproducible next step. Do not start another feature to fill the remaining session.
