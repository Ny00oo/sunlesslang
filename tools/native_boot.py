"""Build the freestanding M17.3 VM fixture with Zig 0.13's Clang and LLD."""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import shutil
import hashlib
import struct
import subprocess as sp
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'native'


def run(*args):
    sp.run(args, check=True, timeout=60)


def build(out, variant='normal'):
    zig = shutil.which(os.environ.get('ZIG', 'zig'))
    if not zig and 'ZIG' not in os.environ:
        spec = importlib.util.find_spec('ziglang')
        if spec and spec.origin:
            zig = Path(spec.origin).with_name('zig.exe' if os.name == 'nt' else 'zig')
    if not zig:
        raise SystemExit('Install ziglang==0.13.0 or set ZIG to the executable')
    zig = Path(zig).resolve()
    include = zig.parent / 'lib/include'
    if not (include / 'stdint.h').is_file():
        raise SystemExit('Set ZIG to the Zig 0.13 executable beside lib/include')
    out.mkdir(parents=True, exist_ok=True)
    flags = ['-emit-obj', '-ffreestanding', '-internal-isystem', include,
             '-disable-red-zone', '-target-feature', '-sse', '-target-feature', '-mmx',
             '-Os', '-std=c17', '-Wall', '-Wextra', '-Werror']
    kernel_flags = ['-DUNEXPECTED_FAULT'] if variant == 'unhandled' else []
    run(zig, '-cc1', '-triple', 'x86_64-unknown-none-elf', *flags, *kernel_flags,
        SRC/'kernel.c', '-o', out/'kernel.o')
    run(zig, 'ld.lld', '-T', SRC/'kernel.ld', '-z', 'max-page-size=4096',
        out/'kernel.o', '-o', out/'kernel.elf')
    elf = bytearray((out/'kernel.elf').read_bytes())
    if variant == 'bad-elf':
        elf[68] = 7  # writable + executable
    (out/'kernel.inc').write_text('_Alignas(8) static const Byte kernel_image[] = {' +
                                  ','.join(map(str, elf)) + '};\n', encoding='ascii')
    define = {'bad-version': ['-DBAD_VERSION'], 'bad-range': ['-DBAD_RANGE'],
              'retry': ['-DSTALE_KEYS=2'], 'exhaust': ['-DSTALE_KEYS=3']}.get(variant, [])
    run(zig, '-cc1', '-triple', 'x86_64-pc-windows-msvc', *flags, '-I', out,
        *define, SRC/'loader.c', '-o', out/'loader.obj')
    run(zig, 'lld-link', '/subsystem:efi_application', '/entry:efi_main', '/nodefaultlib',
        '/timestamp:0', '/base:0x10000000', '/out:' + str(out/'BOOTX64.EFI'), out/'loader.obj')
    image = fat((out/'BOOTX64.EFI').read_bytes())
    (out/'sunless.img').write_bytes(image)


def fat(efi):
    """8 MiB superfloppy, FAT16, one sector per cluster, two FAT copies."""
    disk = bytearray(16384*512)
    disk[:3] = b'\xeb\x3c\x90'
    struct.pack_into('<8sHBHBHHBHHHIIBBBI11s8s', disk, 3,
                     b'SUNLESS ', 512, 1, 1, 2, 512, 16384, 0xf8, 64, 32, 16,
                     0, 0, 128, 0, 41, 171, b'SUNLESS    ', b'FAT16   ')
    disk[510:512] = b'\x55\xaa'
    root = 129*512
    data = root + 32*512
    count = (len(efi)+511)//512
    if not count or count > 16384-163:
        raise ValueError('EFI size')
    entries = [0xfff8, 0xffff, 0xffff, 0xffff, *range(5, 4+count), 0xffff]
    for offset in (512, 65*512):
        struct.pack_into('<' + 'H'*len(entries), disk, offset, *entries)

    def entry(pos, name, cluster, size=0):
        struct.pack_into('<11sB14xHI', disk, pos, name.ljust(11), 32 if size else 16, cluster, size)

    entry(root, b'EFI', 2)
    for i, sub in enumerate((b'BOOT', b'BOOTX64 EFI')):
        pos = data + 512*i
        entry(pos, b'.', i+2)
        entry(pos+32, b'..', 2 if i else 0)
        entry(pos+64, sub, i+3, len(efi) if i else 0)
    disk[data+1024:data+1024+len(efi)] = efi
    return disk


def smoke(image, ram, cpus, variant, report):
    from boot_contract import validate
    qemu = os.environ.get('QEMU', 'qemu-system-x86_64')
    code = Path(os.environ.get('OVMF_CODE', '/usr/share/OVMF/OVMF_CODE_4M.fd')).resolve()
    template = Path(os.environ.get('OVMF_VARS', '/usr/share/OVMF/OVMF_VARS_4M.fd')).resolve()
    if not shutil.which(qemu):
        raise SystemExit('Set QEMU to qemu-system-x86_64')
    if not all(p.is_file() for p in (code, template, image)):
        raise SystemExit('Check OVMF_CODE, OVMF_VARS and the image path')
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        shutil.copyfile(template, folder/'vars.fd')
        shutil.copyfile(code, folder/'code.fd')
        shutil.copyfile(image, folder/'disk.img')
        cmd = [qemu, '-no-user-config', '-machine', 'q35', '-accel', 'tcg', '-cpu', 'max', '-m', str(ram),
               '-smp', str(cpus), '-nic', 'none', '-display', 'none', '-monitor', 'none',
               '-no-reboot', '-serial', 'file:serial.log',
               '-device', 'isa-debug-exit,iobase=0xf4,iosize=0x04',
               '-drive', 'if=pflash,unit=0,format=raw,readonly=on,file=code.fd',
               '-drive', 'if=pflash,unit=1,format=raw,file=vars.fd',
               '-drive', 'if=virtio,format=raw,readonly=on,file=disk.img']
        if Path(qemu).is_absolute() and (Path(qemu).parent/'share').is_dir():
            cmd += ['-L', str(Path(qemu).parent/'share')]
        try:
            result = sp.run(cmd, cwd=folder, timeout=60)
        finally:
            if (folder/'serial.log').exists():
                shutil.copyfile(folder/'serial.log', report)
        lines = (folder/'serial.log').read_bytes().splitlines()
        markers = [line for line in lines if line.startswith(b'SUNLESS:')]
        expected = [b'SUNLESS:LOADER']
        if variant in ('retry', 'exhaust'):
            expected.extend([b'SUNLESS:RETRY'] * 2)
        if variant not in ('bad-elf', 'exhaust'):
            expected.append(b'SUNLESS:EXIT')
        good = variant in ('normal', 'retry')
        entered = good or variant == 'unhandled'
        expected.append(b'SUNLESS:KERNEL' if entered else b'SUNLESS:ERROR')
        if entered:
            expected.extend([b'SUNLESS:PHYSICAL', b'SUNLESS:GUARD', b'SUNLESS:MEMORY',
                             b'SUNLESS:EXCEPTIONS'])
            expected.extend([b'SUNLESS:IRQ0', b'SUNLESS:TIMER'] if good else [b'SUNLESS:FAULT'])
        # isa-debug-exit maps the guest value n to process status (2*n+1).
        status = 3 if good else (7 if variant in ('bad-elf', 'exhaust') else 5)
        if variant == 'unhandled':
            status = 9
        if variant == 'unhandled' and (not lines or lines[-1] != b'06'):
            raise RuntimeError('missing fatal invalid-opcode diagnostic')
        if markers != expected or result.returncode != status:
            raise RuntimeError((report, markers, result.returncode))
        record = dict(case=variant, memory_mib=ram, cpus=cpus, exit_status=result.returncode,
                      markers=[m.decode('ascii') for m in markers],
                      sha256=hashlib.sha256(image.read_bytes()).hexdigest())
        if entered:
            blob = bytes.fromhex(lines[lines.index(b'SUNLESS:KERNEL')-1].decode('ascii'))
            areas = validate(blob, 0x2010000)
            total = sum(b-a for a,b in areas['free'])
            if not ram*1024**2//2 < total < ram*1024**2:
                raise ValueError('unexpected memory size')
            numbers = lines[lines.index(b'SUNLESS:PHYSICAL')+1].split()
            pages, runs, largest, holes, ticks = map(int, numbers)
            lengths = [(end-start)//4096 for start, end in areas['free']]
            if (pages != total//4096 or runs != len(lengths) or largest != max(lengths)
                    or holes != sum((length+1)//2 for length in lengths) or ticks <= 0):
                raise ValueError('kernel counters disagree with SUNBOOT')
            record.update(sunboot_bytes=len(blob), free_pages=pages, initial_runs=runs,
                          largest_run_pages=largest, fragmented_runs=holes,
                          tsc_ticks_per_1024_reservations=ticks)
            print('SUNBOOT', len(blob), 'bytes, free pages:', total//4096)
        if good:
            ticks, ns, wakes, periodic = map(int, lines[lines.index(b'SUNLESS:TIMER')+1].split())
            if (ticks < 12 or ns != ticks*11932*10**9//1193182 or
                    not 1 <= wakes <= 10 or periodic != ticks//2):
                raise ValueError('inconsistent clock, wakeup or expiration count')
            record.update(irq0=ticks, monotonic_ns=ns, wakeups=wakes, periodic=periodic)
            print('IRQ0', ticks, 'monotonic ns', ns, 'wakeups', wakes)
        print(variant, ram, cpus, 'OK', flush=True)
        return record


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=ROOT/'.tmp/native')
    parser.add_argument('--test', action='store_true')
    parser.add_argument('--image', type=Path, help='test an existing VM image without compiling')
    args = parser.parse_args()
    if args.image and args.test:
        parser.error('--test builds its own image')
    args.out.mkdir(parents=True, exist_ok=True)
    if not args.image:
        build(args.out)
    image = args.image or args.out/'sunless.img'
    if not image.is_file() or image.stat().st_size != 8388608:
        parser.error('expected an 8 MiB M17.3 image')
    digest = hashlib.sha256(image.read_bytes()).hexdigest()
    print('SHA256', digest, flush=True)
    results = []
    if args.test or args.image:
        for ram, cpus in ((1024, 1), (2048, 2)):
            results.append(smoke(image, ram, cpus, 'normal', args.out/f'boot-{ram}.log'))
            if hashlib.sha256(image.read_bytes()).hexdigest() != digest:
                raise RuntimeError('image changed')
    if args.test:
        for variant in ('bad-version', 'bad-elf', 'bad-range', 'retry', 'exhaust', 'unhandled'):
            build(args.out/variant, variant)
            results.append(smoke(args.out/variant/'sunless.img', 1024, 1, variant,
                                 args.out/f'{variant}.log'))
    if results:
        (args.out/'report.json').write_text(json.dumps(results, indent=2) + '\n', encoding='ascii')
