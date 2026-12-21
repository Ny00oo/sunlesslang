#!/usr/bin/env python3
"""Host adapter for the self-hosted compiler. No source compiler fallback."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

from check_bundle import ROOT, pack


def compile_module(source, output, root, vm, driver):
    # Publish only a verified file, on the same filesystem and without overwrite.
    if os.path.lexists(output):
        raise FileExistsError(output)
    raw = pack(source, root)
    if len(raw) > 1048576:
        raise ValueError('source bundle exceeds 1 MiB')
    with tempfile.TemporaryDirectory(dir=output.parent.resolve()) as work:
        src = Path(work) / 'src'
        dst = Path(work) / 'dst'
        src.mkdir()
        dst.mkdir()
        (src / 'input').write_bytes(raw)
        result = subprocess.run([vm, '--compiler-budget', '--allow-read', src,
                                 '--allow-write', dst, 'exec', driver, 'Compile',
                                 'input', 'module.slb'], stdout=subprocess.PIPE, check=True)
        status = json.loads(result.stdout)
        if status != {'tag': 'Ok', 'values': [None]}:
            raise ValueError(f'Compile failed: {status}')
        module = dst / 'module.slb'
        verified = subprocess.check_output([vm, 'verify', module])
        if verified.strip() != b'OK SLB4':
            raise ValueError('expected a verified SLB4 module')
        os.link(module, output, follow_symlinks=False)


def main():
    parser = argparse.ArgumentParser(description='Compile a Sunless source graph to a new SLB4 file.')
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--root', type=Path, help='import root, defaults to the source directory')
    parser.add_argument('--vm', type=Path, default=ROOT / ('sunless-vm.exe' if os.name == 'nt' else 'sunless-vm'))
    parser.add_argument('--driver', type=Path, default=ROOT / 'compiler_sun/driver.slb')
    args = parser.parse_args()
    try:
        compile_module(args.source, args.output, args.root, args.vm.resolve(), args.driver.resolve())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'sunlessc: {error}\n')


if __name__ == '__main__':
    main()
