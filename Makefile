CC ?= cc
CFLAGS ?= -O2 -g
FLAGS = -std=c17 -Wall -Wextra -ffp-contract=off -Wpedantic -Werror -Icompiler -Iruntime -Itools/project
SRC = $(wildcard compiler/*.c runtime/*.c) tools/cli/main.c tools/project/project.c
VMSRC = compiler/shared.c $(wildcard runtime/*.c) tools/cli/main.c
SLICE_SRC = $(filter-out tools/cli/main.c,$(VMSRC)) tests/vm_slices.c
SANFLAGS = -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie
LEXREF = compiler/lexer.c compiler/source.c tests/lexer_reference.c
FAULTSRC = $(SRC) tests/read_faults.c -Wl,--wrap=read,--wrap=pread,--wrap=fstat,--wrap=realloc,--wrap=write
.PHONY: all clean test sanitize selfhost reference bootstrap
all: sunless-vm
reference: sunless
sunless-linux: $(SRC) $(wildcard runtime/*.h compiler/*.h runtime/storage/*)
	$(CC) $(FLAGS) $(CFLAGS) -DSUNLESS_X11 $(SRC) -o $@ -lX11 -pthread -lcrypto -lm
.PHONY: native-image native-console native-desktop test-native-layout test-native-memory test-native-timers test-native-input test-native-bus test-native-savefs test-native-scheduler test-native-vm test-native-audio test-native-install test-native-console test-native-desktop test-native-compositor test-native-apps test-native-hal test-native-framebuffer test-native-boot
NATIVE_PY = $(if $(filter Windows_NT,$(OS)),python,python3)
native-desktop:
	$(NATIVE_PY) -B tools/native_desktop.py --build

native-console:
	$(NATIVE_PY) -B tools/native_console.py --build

native-image:
	$(NATIVE_PY) -B tools/native_boot.py

test-native-layout:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_layout.c -o .tmp/native-layout.exe
	./.tmp/native-layout.exe

test-native-memory:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_memory.c -o .tmp/native-memory.exe
	./.tmp/native-memory.exe

test-native-timers:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_timers.c -o .tmp/native-timers.exe
	./.tmp/native-timers.exe

test-native-input:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_input.c -o .tmp/native-input.exe
	./.tmp/native-input.exe

test-native-bus:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_bus.c -o .tmp/native-bus.exe
	./.tmp/native-bus.exe

test-native-savefs:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_savefs.c -o .tmp/native-savefs.exe
	./.tmp/native-savefs.exe
	$(NATIVE_PY) -B tests/native_data.py

test-native-scheduler:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_scheduler.c -o .tmp/native-scheduler.exe
	./.tmp/native-scheduler.exe

test-native-vm:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_vm.c -o .tmp/native-vm.exe
	./.tmp/native-vm.exe

test-native-audio:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_audio.c -o .tmp/native-audio.exe
	./.tmp/native-audio.exe

test-native-install:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_install.c -o .tmp/native-install.exe
	./.tmp/native-install.exe

test-native-desktop:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_desktop.c -o .tmp/native-desktop.exe
	./.tmp/native-desktop.exe

test-native-compositor:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_compositor.c -o .tmp/native-compositor.exe
	./.tmp/native-compositor.exe

test-native-apps:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_apps.c -o .tmp/native-apps.exe
	./.tmp/native-apps.exe

test-native-hal:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_hal.c runtime/frame.c runtime/window.c runtime/save.c -o .tmp/native-hal.exe
	./.tmp/native-hal.exe

test-native-framebuffer:
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -O2 tests/native_framebuffer.c -o .tmp/native-framebuffer.exe
	./.tmp/native-framebuffer.exe
	$(NATIVE_PY) -B tests/m17_4_display.py

test-native-boot: test-native-contract test-native-layout test-native-memory test-native-timers test-native-input test-native-bus test-native-savefs test-native-scheduler test-native-vm test-native-audio test-native-install test-native-console test-native-desktop test-native-compositor test-native-apps test-native-hal test-native-framebuffer
	$(NATIVE_PY) -B tools/native_boot.py --test
	$(NATIVE_PY) -B tests/m17_9_link.py

.PHONY: test-native-contract
test-native-contract:
	$(NATIVE_PY) -B tests/m17_0_boot.py

.PHONY: test-slm
test-slm: sunless
	python3 tests/m16_7_slm.py
selfhost: sunless-vm
	mkdir -p .tmp
	@set -e; dir=$$(mktemp -d .tmp/selfhost.XXXXXXXX); \
	trap 'rm -rf "$$dir"' EXIT; \
	python3 tools/sunlessc.py compiler_sun/Driver.sun "$$dir/driver.slb"; \
	cmp compiler_sun/driver.slb "$$dir/driver.slb"; \
	sha256sum "$$dir/driver.slb"
sunless-vm: $(VMSRC) $(wildcard runtime/storage/* compiler/*.h runtime/*.h)
	$(CC) $(FLAGS) $(CFLAGS) -DVM_ONLY $(VMSRC) -o $@ -pthread -lcrypto -lm
vm-slices: $(SLICE_SRC) tests/geometry.h tests/tiles.h tests/tiles3.h tests/lighting.h tests/physics_batch.h tests/navigation_batch.h tests/motion_batch.h $(wildcard runtime/storage/* compiler/*.h runtime/*.h)
	$(CC) $(FLAGS) $(CFLAGS) -DVM_ONLY $(SLICE_SRC) -o $@ -pthread -lcrypto -lm
.PHONY: test-m112
test-m112: sunless-vm vm-slices
	python3 tests/m11_2_slices.py

sunless-vm-san: $(VMSRC) $(wildcard runtime/storage/* compiler/*.h runtime/*.h)
	$(CC) $(FLAGS) $(SANFLAGS) -DVM_ONLY $(VMSRC) -o $@ -pthread -lcrypto -lm
bootstrap: sunless sunless-vm
	python3 tests/m6_bootstrap.py
sunless: $(SRC) $(wildcard runtime/storage/* compiler/*.h runtime/*.h tools/project/*.h)
	$(CC) $(FLAGS) $(CFLAGS) $(SRC) -o $@ -pthread -lcrypto -lm
.tmp/lexer-ref: $(LEXREF) $(wildcard compiler/*.h)
	mkdir -p .tmp
	$(CC) $(FLAGS) $(CFLAGS) $(LEXREF) -o $@ -lcrypto
.PHONY: test-base test-emit sanitize-base sanitize-emit sanitize-bootstrap
test: test-native-contract test-native-memory test-native-timers test-native-input test-native-bus test-native-savefs test-native-scheduler test-native-vm test-native-audio test-native-install test-native-console test-native-desktop test-native-compositor test-native-apps test-native-hal test-native-framebuffer test-slm test-unlimited test-hardware test-models test-gamegen test-pipeline test-templates test-guides test-catalog test-interchange test-lifecycle test-sunapp test-widgets test-voxels test-navigation test-effects test-animation test-physics3d test-collision test-scenes test-loop test-visual test-resources test-benchmark test-api test-storage test-save test-frame test-base test-emit bootstrap test-host test-m112
.PHONY: test-host sanitize-host
test-host: sunless-vm
	python3 tests/m7_host.py
sanitize-host: sunless-vm-san
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS_VM=./sunless-vm-san python3 tests/m7_host.py
test-emit: sunless
	python3 tests/m6_emit.py
test-base: sunless .tmp/lexer-ref
	mkdir -p .tmp
	$(CC) $(FLAGS) $(CFLAGS) $(FAULTSRC) -o .tmp/read-faults -pthread -lcrypto -lm
	python3 tests/direct_read.py
	python3 tests/ranges.py
	python3 tests/partial.py
	python3 tests/rows.py
	python3 tests/balanced.py
	python3 tests/profile.py
	python3 tests/compare_profiles.py
	python3 tests/regress.py
	python3 tests/diagnostics.py
	python3 tests/trace.py
	python3 tests/sourcemap.py
	python3 tests/engine.py
	python3 tests/entities.py
	python3 tests/components.py
	python3 tests/scheduler.py
	python3 tests/replay.py
	python3 tests/rollback.py
	python3 tests/chain.py
	python3 tests/rolling.py
	python3 tests/step.py
	python3 tests/test.py
	python3 tests/m2.py
	python3 tests/m3.py
	python3 tests/slb2.py
	python3 tests/modules.py
	python3 tests/project.py
	python3 tests/effects.py
	python3 tests/files.py
	python3 tests/bootstrap.py
	LEXREF=.tmp/lexer-ref python3 tests/m6_lexer.py
	python3 tests/m6_parser.py
	python3 tests/m6_check.py
	python3 tools/check_source_limits.py
	python3 tests/bytes_ops.py
	python3 tests/generics.py
	python3 tests/records.py
	python3 tests/variants.py
	python3 tests/loading.py
	python3 tests/texture.py
	python3 tests/views.py
sunless-san: $(SRC) $(wildcard runtime/storage/* compiler/*.h runtime/*.h tools/project/*.h)
	$(CC) $(FLAGS) $(SANFLAGS) $(SRC) -o $@ -pthread -lcrypto -lm
sanitize: sanitize-api sanitize-base sanitize-emit sanitize-bootstrap sanitize-host
sanitize-emit: sunless-san
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/m6_emit.py
sanitize-bootstrap: sunless-san sunless-vm-san
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/m6_bootstrap.py
sanitize-base: sunless-san
	mkdir -p .tmp
	$(CC) $(FLAGS) $(SANFLAGS) $(FAULTSRC) -o .tmp/read-faults -pthread -lcrypto -lm
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/test.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/m2.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/m3.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/slb2.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/modules.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/project.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/effects.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/files.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/bootstrap.py
	$(CC) $(FLAGS) $(SANFLAGS) $(LEXREF) -o .tmp/lexer-ref-san -lcrypto
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san LEXREF=.tmp/lexer-ref-san python3 tests/m6_lexer.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/m6_parser.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/m6_check.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tools/check_source_limits.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/bytes_ops.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/generics.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/records.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/variants.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/loading.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/texture.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/views.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/direct_read.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/ranges.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/partial.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/rows.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/balanced.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/profile.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/compare_profiles.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/regress.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/diagnostics.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/trace.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/sourcemap.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/engine.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/entities.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/components.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/scheduler.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/replay.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/rollback.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/chain.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/rolling.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san python3 tests/step.py
clean:
	rm -f .tmp/native-hal.exe .tmp/native-scheduler.exe .tmp/native-savefs.exe .tmp/native-bus.exe .tmp/native-input.exe .tmp/native-framebuffer.exe .tmp/native-timers.exe .tmp/native-memory.exe sunless-linux vm-storage vm-slices vm-stage.exe vm-slices.exe frame-test.exe frame-scalar.exe save-test.exe sunless sunless.exe sunlessapps.exe sunlessconsole.exe console-test.exe sunless-driver.o sunless-guide.o win-engine.exe sunless-san sunless-vm.exe .tmp/wincheck/*.o .tmp/wincheck/names sunless-vm sunless-vm-san .tmp/read-faults .tmp/lexer-ref .tmp/lexer-ref-san

vm-storage: $(VMSRC) $(wildcard runtime/storage/*)
	$(CC) $(FLAGS) $(CFLAGS) -DVM_ONLY -DSUNLESS_STAGE_TEST $(VMSRC) -o $@ -pthread -lcrypto -lm

.PHONY: test-api sanitize-api
test-api: sunless sunless-vm
	python3 tests/m11_4_api.py
sanitize-api: sunless-san sunless-vm-san
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san SUNLESS_VM=./sunless-vm-san python3 tests/m15_1_guides.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san SUNLESS_VM=./sunless-vm-san python3 tests/m15_0_catalog.py
	UBSAN_OPTIONS=halt_on_error=1 SUNLESS=./sunless-san SUNLESS_VM=./sunless-vm-san python3 tests/m11_4_api.py

.PHONY: test-storage
test-storage: sunless sunless-vm vm-storage
	python3 tests/m11_3_storage.py

.PHONY: test-save
test-save: tests/save_host.c runtime/save.c runtime/storage/save.h runtime/watchdog.c runtime/watchdog.h
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) tests/save_host.c runtime/save.c runtime/watchdog.c -o save-test.exe
	./save-test.exe

.PHONY: test-frame
test-frame: runtime/input.h compiler/utf8.h tests/frame_host.c runtime/window.c runtime/frame.c runtime/window.h runtime/frame.h runtime/raster2d.c runtime/raster2d.h runtime/raster3d.c runtime/raster3d.h
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) tests/frame_host.c runtime/window.c runtime/frame.c runtime/raster2d.c runtime/raster3d.c -o frame-test.exe -lm
	./frame-test.exe
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) -DSUNLESS_NO_SIMD tests/frame_host.c runtime/window.c runtime/frame.c runtime/raster2d.c runtime/raster3d.c -o frame-scalar.exe -lm
	./frame-scalar.exe

# Standalone Windows VM. No source compiler, Linux syscalls or libcrypto.
ifeq ($(OS),Windows_NT)
WINCC ?= gcc
WINDRES ?= windres
else
WINCC ?= x86_64-w64-mingw32-gcc
WINDRES ?= x86_64-w64-mingw32-windres
endif
WINFLAGS = -DVM_ONLY -D_WIN32_WINNT=0x0602 -D__USE_MINGW_ANSI_STDIO=1
AUDIO_LIBS = -l:libvorbisfile.a -l:libvorbis.a -l:libogg.a -lwinmm
.PHONY: windows windows-check
ifeq ($(OS),Windows_NT)
windows: sunless-vm.exe sunless.exe sunlessapps.exe sunlessconsole.exe

win-engine.exe: runtime/win_gl.h runtime/input.h tests/win_engine.c runtime/watchdog.c runtime/window.c runtime/frame.c runtime/raster2d.c runtime/winhost.c runtime/wintext.c runtime/raster3d.c runtime/winaudio.c runtime/midi.h runtime/gm_bank.h runtime/raycast.h runtime/raster3d.h runtime/isolate.h runtime/winhost.h runtime/watchdog.h runtime/window.h runtime/frame.h runtime/raster2d.h runtime/wintext.h compiler/utf8.h runtime/winname.h
	$(WINCC) $(FLAGS) $(WINFLAGS) -O2 -static-libgcc -municode -DSUNLESS_ENGINE_TEST tests/win_engine.c runtime/watchdog.c runtime/window.c runtime/frame.c runtime/raster2d.c runtime/winhost.c runtime/wintext.c runtime/raster3d.c runtime/winaudio.c -o $@ -lntdll -lbcrypt -lm -lgdi32 -lopengl32 -luser32 -ldwrite $(AUDIO_LIBS)

vm-slices.exe: $(SLICE_SRC) tests/geometry.h tests/tiles.h tests/tiles3.h tests/lighting.h tests/physics_batch.h tests/navigation_batch.h tests/motion_batch.h $(wildcard runtime/storage/* compiler/*.h runtime/*.h) Makefile
	$(WINCC) $(FLAGS) $(WINFLAGS) -DSUNLESS_CONSOLE_ONLY -O2 -static -municode $(SLICE_SRC) -o $@ -lntdll -lbcrypt -lm -luser32

vm-stage.exe: $(VMSRC) $(wildcard runtime/storage/* compiler/*.h runtime/*.h) Makefile
	$(WINCC) $(FLAGS) $(WINFLAGS) -DSUNLESS_CONSOLE_ONLY -DSUNLESS_STAGE_TEST -O2 -static -municode $(VMSRC) -o $@ -lntdll -lbcrypt -lm -luser32

win-names.exe: tests/win_names.c runtime/winname.h
	$(WINCC) $(FLAGS) tests/win_names.c -o $@
else
windows:
	@if command -v "$(WINCC)" >/dev/null 2>&1; then \
		$(MAKE) sunless-vm.exe sunless.exe sunlessapps.exe sunlessconsole.exe; \
	else \
		echo "$(WINCC) unavailable: checking Windows branches only (no EXE)"; \
		$(MAKE) windows-check; \
	fi
endif

sunlessapps.exe sunlessconsole.exe: tools/launcher/sunlessapps_win.c runtime/winname.h Makefile
	$(WINCC) $(FLAGS) $(if $(filter sunlessconsole.exe,$@),-DSUNLESS_CONSOLE_LAUNCHER) -O2 -static-libgcc -municode -mwindows $< -o $@ -lgdi32 -luser32

GUIDE = tools/cli/guide.rc tools/cli/resource.h SUNLESS_AI_PROMPT.md
sunless-guide.o: $(GUIDE)
	$(WINDRES) -I. -Itools/cli -i tools/cli/guide.rc -O coff -o $@

sunless-driver.o: tools/cli/driver.rc $(GUIDE) compiler_sun/driver.slb
	$(WINDRES) -I. -Itools/cli -i tools/cli/driver.rc -O coff -o $@

CLISRC = tools/cli/packer.c
CLIHEADERS = tools/cli/cli_cmds.c tools/cli/cli_host.h tools/cli/cli_host.inc tools/cli/packer.h tools/cli/stdlib.inc
sunless.exe: $(VMSRC) $(CLISRC) $(CLIHEADERS) $(wildcard runtime/storage/* compiler/*.h runtime/*.h) sunless-driver.o Makefile
	$(WINCC) $(FLAGS) $(WINFLAGS) -DSUNLESS_CLI -O2 -static -municode $(VMSRC) $(CLISRC) sunless-driver.o -o $@ -lntdll -lbcrypt -lm -lgdi32 -lopengl32 -luser32 -ldwrite $(AUDIO_LIBS)

sunless-vm.exe: $(VMSRC) $(wildcard runtime/storage/* compiler/*.h runtime/*.h) sunless-guide.o Makefile
	$(WINCC) $(FLAGS) $(WINFLAGS) -O2 -static -municode $(VMSRC) sunless-guide.o -o $@ -lntdll -lbcrypt -lm -lgdi32 -lopengl32 -luser32 -ldwrite $(AUDIO_LIBS)

# Only a compiler check. The declaration fixture has no linkable API stubs.
# Some libc headers (notably musl) fix wchar_t independently of -fshort-wchar.
# Prefer Windows width where the host headers and literals agree.
WINCHECK_WCHAR = $(shell printf '%s\n' 'wchar_t probe[]=L"x";' | $(CC) -x c -include wchar.h -fshort-wchar -Werror -fsyntax-only - >/dev/null 2>&1 && echo -fshort-wchar)
windows-check:
	@mkdir -p .tmp/wincheck
	$(CC) $(FLAGS) $(WINFLAGS) -D_WIN32 -DSUNLESS_WIN_CHECK -Itests $(WINCHECK_WCHAR) -fsyntax-only $(VMSRC)
	@set -e; for src in $(VMSRC); do \
		$(CC) $(FLAGS) $(WINFLAGS) -D_WIN32 -DSUNLESS_WIN_CHECK -Itests $(WINCHECK_WCHAR) -O2 \
			-c "$$src" -o ".tmp/wincheck/$${src##*/}.o"; \
	done
	$(CC) -r $(addprefix .tmp/wincheck/,$(addsuffix .o,$(notdir $(VMSRC)))) -o .tmp/wincheck/combined.o
	$(CC) $(FLAGS) tests/win_names.c -o .tmp/wincheck/names
	.tmp/wincheck/names

.PHONY: test-unlimited
test-unlimited: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m16_5_unlimited.py

.PHONY: test-hardware
test-hardware:
	$(BENCH_PY) tests/m16_4_hardware.py

.PHONY: benchmark test-benchmark
ifeq ($(OS),Windows_NT)
BENCH_CLI = sunless.exe
BENCH_PY = python
else
BENCH_CLI = sunless
BENCH_PY = python3
endif
benchmark: $(BENCH_CLI)
	$(BENCH_PY) tools/benchmark.py --raw .tmp/benchmark-raw.json
test-benchmark: $(BENCH_CLI)
	$(BENCH_PY) tests/m12_0_benchmark.py
	$(BENCH_PY) tools/benchmark.py --smoke --output .tmp/benchmark-smoke.json

.PHONY: test-resources
test-resources: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe vm-slices.exe,sunless-vm vm-slices)
	$(BENCH_PY) tests/m12_2_resources.py

.PHONY: test-visual compare-render
test-visual:
	$(BENCH_PY) tests/m12_5_visual.py
	$(BENCH_PY) tools/visual_regression.py
compare-render: $(BENCH_CLI) test-visual
	$(BENCH_PY) tools/compare_render.py

.PHONY: test-loop
test-loop: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m13_0_loop.py

.PHONY: test-scenes
test-scenes: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m13_1_scenes.py

.PHONY: test-collision
test-collision: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m13_2_collision.py

.PHONY: test-physics3d
test-physics3d: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m13_3_physics.py

.PHONY: test-animation
test-animation: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m13_4_animation.py

.PHONY: test-effects
test-effects: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m13_5_effects.py

.PHONY: test-navigation
test-navigation: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m13_6_navigation.py

.PHONY: test-voxels
test-voxels: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m13_7_voxels.py

.PHONY: test-widgets
test-widgets: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m14_1_widgets.py

.PHONY: test-sunapp
test-sunapp: $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m14_3_package.py

.PHONY: test-lifecycle
test-lifecycle: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m14_4_lifecycle.py

.PHONY: test-interchange
test-interchange: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless-vm)
	$(BENCH_PY) tests/m14_5_interchange.py

.PHONY: test-catalog
test-catalog: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(BENCH_PY) tests/m15_0_catalog.py

.PHONY: test-guides
test-guides: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(BENCH_PY) tests/m15_1_guides.py

.PHONY: test-templates
test-templates: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(BENCH_PY) tests/m15_2_templates.py

.PHONY: test-pipeline
test-pipeline: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(BENCH_PY) tests/m15_3_pipeline.py

.PHONY: test-gamegen
test-gamegen: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(BENCH_PY) tests/m15_4_gamegen.py

.PHONY: test-models
test-models: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(BENCH_PY) tests/m15_5_models.py

.PHONY: test-console
test-console: sunlessconsole.exe
	$(WINCC) $(FLAGS) -O2 -Iruntime tests/m16_0_console.c -o console-test.exe -lgdi32 -luser32
	./console-test.exe

.PHONY: test-library
test-library: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(BENCH_PY) tests/m16_1_library.py

.PHONY: test-family
test-family: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe sunlessconsole.exe,sunless sunless-vm)
	$(BENCH_PY) tests/m16_2_family.py

.PHONY: test-math-mage
test-math-mage: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(BENCH_PY) tests/m16_3_math_mage.py

.PHONY: test-desktop-rc
test-desktop-rc: native-desktop
	$(NATIVE_PY) -B tests/desktop_rc.py
	$(NATIVE_PY) -B .tmp/desktop/Sunless-M18.9-RC1.pyz --check-rc

.PHONY: test-cpu
test-cpu: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(NATIVE_PY) -c "from pathlib import Path; Path('.tmp').mkdir(exist_ok=True)"
	$(if $(filter Windows_NT,$(OS)),$(WINCC),$(CC)) $(FLAGS) runtime/cpu.c tests/cpu_plan.c -o .tmp/cpu-plan.exe
	./.tmp/cpu-plan.exe
	$(NATIVE_PY) -B tests/m19_1_cpu.py

.PHONY: test-pool
test-pool: test-cpu
	$(if $(filter Windows_NT,$(OS)),$(WINCC) -static,$(CC) -pthread) $(FLAGS) -DSUNLESS_POOL_TEST runtime/cpu.c runtime/sync.c runtime/thread_pool.c tests/thread_pool.c -o .tmp/thread-pool.exe
	$(NATIVE_PY) -c "import subprocess; subprocess.run(['./.tmp/thread-pool.exe'],check=True,timeout=60)"
	$(NATIVE_PY) -B tests/m19_2_pool.py

.PHONY: test-jobs
test-jobs: test-pool
	$(if $(filter Windows_NT,$(OS)),$(WINCC) -static,$(CC) -pthread) $(FLAGS) -DSUNLESS_POOL_TEST runtime/cpu.c runtime/sync.c runtime/thread_pool.c runtime/jobs.c tests/jobs.c -o .tmp/jobs.exe
	$(NATIVE_PY) -c "import subprocess; subprocess.run(['./.tmp/jobs.exe'],check=True,timeout=60)"
	$(NATIVE_PY) -B tests/m19_3_jobs.py

.PHONY: test-sync
test-sync: test-jobs
	$(if $(filter Windows_NT,$(OS)),$(WINCC) -static,$(CC) -pthread) $(FLAGS) runtime/cpu.c runtime/sync.c runtime/thread_pool.c runtime/jobs.c tests/sync.c -o .tmp/sync.exe
	$(NATIVE_PY) -c "import subprocess; subprocess.run(['./.tmp/sync.exe'],check=True,timeout=60)"
	$(NATIVE_PY) -B tests/m19_4_sync.py

.PHONY: test-vm-batch
test-vm-batch: test-sync
	$(NATIVE_PY) -B tests/m19_5_vm.py

.PHONY: test-parallel
test-parallel: test-vm-batch
	$(NATIVE_PY) -B tests/m19_6_parallel.py

.PHONY: test-async-resources
test-async-resources: test-parallel
	$(NATIVE_PY) -B tests/m19_7_resources.py

.PHONY: test-streaming
test-streaming: test-async-resources
	$(NATIVE_PY) -B tests/m19_8_streaming.py

.PHONY: test-tiles
test-tiles: test-streaming test-frame $(if $(filter Windows_NT,$(OS)),vm-slices.exe,vm-slices)
	./$(if $(filter Windows_NT,$(OS)),vm-slices.exe,vm-slices) --tiles

.PHONY: test-tiles3
test-tiles3: test-tiles
	./$(if $(filter Windows_NT,$(OS)),vm-slices.exe,vm-slices) --tiles3

.PHONY: test-lighting
test-lighting: test-tiles3
	./$(if $(filter Windows_NT,$(OS)),vm-slices.exe,vm-slices) --lighting

.PHONY: test-parallel-physics
test-parallel-physics: test-lighting
	$(NATIVE_PY) -B tests/m19_12_physics.py
	./$(if $(filter Windows_NT,$(OS)),vm-slices.exe,vm-slices) --physics

.PHONY: test-parallel-navigation
test-parallel-navigation: test-parallel-physics
	$(NATIVE_PY) -B tests/m19_13_navigation.py
	./$(if $(filter Windows_NT,$(OS)),vm-slices.exe,vm-slices) --navigation

.PHONY: test-parallel-motion
test-parallel-motion: test-parallel-navigation
	$(NATIVE_PY) -B tests/m19_14_motion.py
	./$(if $(filter Windows_NT,$(OS)),vm-slices.exe,vm-slices) --motion

.PHONY: test-engine-profiler
test-engine-profiler: test-parallel-motion
	$(NATIVE_PY) -B tests/m19_15_profiler.py

.PHONY: test-thread-benchmark thread-benchmark
test-thread-benchmark:
	$(NATIVE_PY) -B tests/m19_16_benchmark.py
thread-benchmark: $(BENCH_CLI)
	$(NATIVE_PY) -B tools/thread_benchmark.py --root .tmp/thread-bench --build

.PHONY: test-thread-demos
test-thread-demos: $(BENCH_CLI) $(if $(filter Windows_NT,$(OS)),sunless-vm.exe,sunless-vm)
	$(NATIVE_PY) -B tests/m19_17_demos.py

.PHONY: test-m19-release
test-m19-release: test-engine-profiler test-thread-benchmark test-thread-demos test-guides
	$(NATIVE_PY) -B tests/m11_4_api.py
	$(NATIVE_PY) -B tools/check_m19.py --rounds 3

.PHONY: test-sls
test-sls: $(if $(filter Windows_NT,$(OS)),sunless.exe sunless-vm.exe,sunless sunless-vm)
	$(NATIVE_PY) -B tests/m20_1_sls.py
	$(NATIVE_PY) -B tests/m20_2_sprites.py
	$(NATIVE_PY) -B tests/m20_3_stream.py
	$(NATIVE_PY) -B tests/m20_4_art.py
	$(NATIVE_PY) -B tests/m20_5_atlas.py
	$(NATIVE_PY) -B tests/m20_6_composite.py
	$(NATIVE_PY) -B tests/m20_7_skeleton.py
	$(NATIVE_PY) -B tests/m20_8_sla.py
	$(NATIVE_PY) -B tests/m20_9_controller.py
	$(NATIVE_PY) -B tests/m20_10_timeline.py
	$(NATIVE_PY) -B tests/m20_11_skills.py
