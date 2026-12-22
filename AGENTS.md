# Sunless Language Development Guidelines

## Project Overview
- **Language**: Sunless programming language (self-hosting compiler)
- **Self-hosting compiler**: `compiler_sun/driver.slb`
- **C17 VM**: `runtime/`
- **Format**: SLB4 bytecode format
- **Windows Support**: M7.1 completed - `mingw32-make windows` builds successfully with SHA-256 `5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7`

## M9.3 diagnostics

- For a failed CLI process, inspect the last JSON line of `error/log_YYYY-MM-DD.log` in the launch directory. Use local time. Check `code`, `hint`, the source site and the innermost frame first.
- Keep command errors on stderr and preserve exit codes. The host appends once on nonzero exit, independently of guest write permissions. Never commit logs or publish raw arguments.
- Run `mingw32-make windows`, then `py -3 tests/m9_3_error_log.py`. If the embedded compiler changes, verify the phase names and record layouts in `tools/cli/packer.c` against the Sunless driver.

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
