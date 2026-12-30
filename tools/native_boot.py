"""Build the freestanding M17.6 VM fixture with Zig 0.13's Clang and LLD."""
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
    if variant in ('reference', 'reference-small'):
        kernel_flags.append('-DSTATIC_REFERENCE')
    if variant == 'bad-usb':
        kernel_flags.append('-DBAD_USB')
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
              'small': ['-DSMALL_MODE'], 'reference-small': ['-DSMALL_MODE'], 'bad-stride': ['-DBAD_STRIDE'],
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


def replay(request, wait):
    """Drive the emulated devices; wait for guest acknowledgements, not sleeps."""
    count = 0

    def send(events, state=None):
        nonlocal count
        request('input-send-event', events=events)
        if state:
            count += 1
            def ready(data):
                rows = [r for r in data.splitlines() if r.startswith(b'UI ') and len(r)==7]
                return len(rows)>=count and rows[count-1] == b'UI '+state.encode()
            wait(ready, state)

    def key(code, down, state=None):
        send([dict(type='key', data=dict(down=down, key=dict(type='qcode', data=code)))], state)

    def button(name, down, state=None):
        send([dict(type='btn', data=dict(button=name, down=down))], state)

    def move(x, y, state):
        send([dict(type='rel', data=dict(axis=a, value=v)) for a,v in [('x',x),('y',y)] if v], state)

    key('tab', True, '1000')
    key('tab', False)
    key('ret', True, '1010')
    request('screendump', filename='pressed.ppm')
    key('ret', False, '1100')
    request('screendump', filename='night.ppm')
    key('spc', True, '1110')
    key('right', True, '2100')
    key('spc', False)
    key('right', False)
    key('left', True, '1100')
    key('left', False)
    move(95, 43, '1103')
    button('left', True, '2113')
    button('left', False, '2203')
    request('screendump', filename='aurora.ppm')
    move(-95, 0, '2202')
    button('left', True, '1212')
    move(-95, 0, '1211')
    button('left', False, '1201')
    button('right', True, '0001')
    button('right', False)
    button('middle', True, '1001')
    button('middle', False)
    key('esc', True, '0001')
    key('esc', False)
    request('screendump', filename='reset.ppm')
    return count


def capture(cmd, folder, interactive, variant, cycles):
    """Wait for the guest's completed frame, then read the emulated display."""
    import threading
    import time
    with sp.Popen(cmd + ['-qmp', 'stdio'], cwd=folder, stdin=sp.PIPE, stdout=sp.PIPE) as vm:
        guard = threading.Timer(60+cycles, vm.kill)
        guard.start()

        def request(name, **args):
            vm.stdin.write(json.dumps(dict(execute=name, arguments=args)).encode()+b'\n')
            vm.stdin.flush()
            for line in vm.stdout:
                msg = json.loads(line)
                if 'error' in msg:
                    raise RuntimeError(msg)
                if 'return' in msg:
                    return msg['return']
            raise RuntimeError('QMP disconnected')

        try:
            if 'QMP' not in json.loads(vm.stdout.readline()):
                raise RuntimeError('QMP unavailable')
            request('qmp_capabilities')
            def wait(predicate, label):
                deadline = time.monotonic()+10
                while vm.poll() is None and time.monotonic()<deadline:
                    try:
                        data = (folder/'serial.log').read_bytes()
                    except (FileNotFoundError, PermissionError):
                        data = b''
                    if b'USB ERROR' in data or b'PCI ERROR' in data:
                        raise RuntimeError(data[-190:])
                    if predicate(data):
                        return
                    time.sleep(.015)
                raise RuntimeError(('guest did not reach', label, data[-420:]))

            marker = b'SUNLESS:INPUT' if interactive else b'SUNLESS:FRAME'
            wait(lambda data: marker in data.splitlines(), marker)
            request('screendump', filename='frame.ppm')
            if interactive:
                replay(request, wait)
                if variant != 'no-usb':
                    wait(lambda d: b'PCI XHCI' in d, 'controller')
                    for i in range(cycles):
                        request('device_add', driver='usb-mouse', id='probe'+str(i), bus='xhci.0', port='1')
                        mark = b'USB REJECT' if variant == 'bad-usb' and not i else b'USB HID'
                        wait(lambda d: d.count(mark)==(1 if variant=='bad-usb' else i+1), mark)
                        if mark == b'USB HID':
                            wait(lambda d: d.count(b'HID ONLINE')==(1 if variant=='bad-usb' else i+1), 'online')
                            if i==cycles-1:
                                request('screendump', filename='usb.ppm')
                        request('device_del', id='probe'+str(i))
                        wait(lambda d: d.count(b'USB REMOVED')==i+1, 'disconnect')
                    wait(lambda d: d.count(b'HID OFFLINE')==(1 if variant=='bad-usb' else cycles), 'offline')
                    if variant=='normal':
                        request('device_del', id='xhci')
                        wait(lambda d: b'PCI REMOVED' in d, 'PCI removal')
                        if '"xhci"' in json.dumps(request('query-pci')):
                            raise RuntimeError('controller still present')
            request('quit')
            vm.wait(timeout=5)
            return vm
        finally:
            guard.cancel()
            if vm.poll() is None:
                vm.kill()
                vm.wait()


def verify_frame(folder, report, lines, mode, interactive):
    import zlib
    w, h, stride, fmt, expected = map(int, lines[lines.index(b'SUNLESS:FRAME')-1].split())
    if (w, h, stride, fmt) != mode:
        raise ValueError('frame mode')
    ppm = (folder/'frame.ppm').read_bytes()
    header = f'P6\n{w} {h}\n255\n'.encode()
    if not ppm.startswith(header) or len(ppm) != len(header)+w*h*3:
        raise ValueError('unexpected screendump format')
    pixels = ppm[len(header):]
    digest = 2166136261
    for r, g, b in struct.iter_unpack('BBB', pixels):
        digest = ((digest ^ ((r<<16)|(g<<8)|b))*16777619) & 0xffffffff
    if digest != expected:
        raise ValueError(('frame mismatch', digest, expected))

    def chunk(tag, payload):
        return struct.pack('>I', len(payload))+tag+payload+struct.pack('>I', zlib.crc32(tag+payload))

    # Known RGB captures are independent of the guest's rolling digest.
    golden = {(1024, 768): '5991a254678882fab0a5a5a7d1df4cef7682be922737dca72fcc37160b6108b2',
              (800, 600): '49d1b68937425f81fb9bbf7077e09057ee511f3f8c693ee905931809b11405ed'}
    def save(name, rgb):
        rows = b''.join(b'\0'+rgb[i:i+w*3] for i in range(0, len(rgb), w*3))
        png = (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
               chunk(b'IDAT', zlib.compress(rows, 9))+chunk(b'IEND', b''))
        name.write_bytes(png)
        return hashlib.sha256(rgb).hexdigest()

    first = save(report.with_suffix('.png'), pixels)
    record = dict(width=w, height=h, stride=stride, format=fmt, rgb_sha256=first)
    if not interactive:
        if golden.get((w, h)) != first:
            raise ValueError('unexpected M17.4 test pattern')
        return record
    images = [first]
    for name in ('pressed', 'night', 'aurora', 'reset'):
        raw = (folder/(name+'.ppm')).read_bytes()
        if not raw.startswith(header) or len(raw) != len(ppm):
            raise ValueError(name)
        images.append(save(report.with_name(report.stem+'-'+name+'.png'), raw[len(header):]))
    states = [r[3:].decode('ascii') for r in lines if r.startswith(b'UI ')]
    if len(states)!=16 or len(set(images))!=5:
        raise ValueError('interaction replay')
    approved = {800: ['633d94e9fb5662567238b52a05677c72ebd46343dfbd361d86ba7d50b262e353',
           '13bd10e2ad263478a8fa5281dbe44c136175f38311d99477cc8478f5657c9176',
           '4c4780f31b42c5d6d3a3e36185331948321bf67d92b5fa202a69520c81b9ef37',
           '8738c27c4536a9ad313549da91936bab8205414b621a747290df029886bcb789',
           'c557a2a296391203e25d94274c1983a14f5e5270311f2cc13cf2304063fe3294',
           'ca90e81bb8b82cb74a50b9601931ae56e635627de150aa46bd8eab238135d957'],
     1024: ['adcb953ab8983e23de49da0a99153319b46de1201e16a0fe7d208d6145d92d0f',
            '953514567b127fc9ca598058867c951fa9d7a55f97872a76f76f9baec7d038d9',
            '1a042e14a162e79f564428e02f89c8f29a8a9c8070730bb773f90ee247eb49fc',
            '7f509da255a3e8bfe7af40c0d4de91d452620734375602a64aa94480258a8153',
            'f5a5b198f6879ce5b946216bea2ea06b0b365629be0ddba34e27060bd2d3ccc9',
            '8531995ec7393ecdaa8f24a0a10c306e335a7b8dd422031a80295a80cddb2e19']}
    if (folder/'usb.ppm').exists():
        raw = (folder/'usb.ppm').read_bytes()
        if not raw.startswith(header) or len(raw) != len(ppm):
            raise ValueError('USB display')
        images.append(save(report.with_name(report.stem+'-usb.png'), raw[len(header):]))
    expected = approved[w][:5] if b'PCI NO XHCI' in lines else approved[w]
    if images != expected:
        raise ValueError('interactive frame regression')
    print(w, h, 'PS/2: 16 transitions, verified frames:', len(images))
    record.update(ui_states=states, scene_hashes=images)
    return record


def smoke(image, ram, cpus, variant, report, show=False, cycles=2):
    from boot_contract import validate, validate_video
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
        if variant != 'no-usb':
            cmd += ['-global', 'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off',
                    '-device','pcie-root-port,id=rp,chassis=1,slot=1',
                    '-device', 'qemu-xhci,id=xhci,bus=rp,p2=4,p3=4']
        if show:
            cmd += ['-device', 'usb-mouse,bus=xhci.0,port=1']
            index = cmd.index('-display')
            del cmd[index:index+2]
            sp.run(cmd, cwd=folder, check=True)
            return
        try:
            if variant == 'headless':
                cmd += ['-vga', 'none']
            interactive = variant in ('normal', 'retry', 'small', 'bad-usb', 'no-usb')
            graphics = interactive or variant in ('reference', 'reference-small')
            result = capture(cmd, folder, interactive, variant, cycles) if graphics else sp.run(cmd, cwd=folder, timeout=60)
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
        good = graphics or variant == 'headless'
        entered = good or variant == 'unhandled'
        expected.append(b'SUNLESS:KERNEL' if entered else b'SUNLESS:ERROR')
        if entered:
            expected.extend([b'SUNLESS:PHYSICAL', b'SUNLESS:GUARD', b'SUNLESS:MEMORY',
                             b'SUNLESS:EXCEPTIONS'])
            expected.extend([b'SUNLESS:IRQ0', b'SUNLESS:TIMER'] if good else [b'SUNLESS:FAULT'])
        if good:
            expected.append(b'SUNLESS:FRAME' if graphics else b'SUNLESS:HEADLESS')
        if interactive:
            expected.append(b'SUNLESS:INPUT')
        # isa-debug-exit maps the guest value n to process status (2*n+1).
        status = 3 if good else (7 if variant in ('bad-elf', 'exhaust') else 5)
        if graphics:
            status = 0  # QMP quit after capture
        if variant == 'unhandled':
            status = 9
        if variant == 'unhandled' and (not lines or lines[-1] != b'06'):
            raise RuntimeError('missing fatal invalid-opcode diagnostic')
        if markers != expected or result.returncode != status:
            raise RuntimeError((report, markers, result.returncode))
        record = dict(case=variant, memory_mib=ram, cpus=cpus, exit_status=result.returncode,
                      markers=[m.decode('ascii') for m in markers],
                      sha256=hashlib.sha256(image.read_bytes()).hexdigest())
        if interactive:
            count = int(lines[lines.index(b'PCI COUNT')+1])
            events = [l.decode() for l in lines if l.startswith((b'PCI ', b'USB ', b'HID '))]
            expected_bus = ['PCI COUNT', 'PCI NO XHCI' if variant=='no-usb' else 'PCI XHCI']
            if variant!='no-usb':
                for i in range(cycles):
                    if variant=='bad-usb' and not i:
                        expected_bus += ['USB REJECT', 'USB REMOVED']
                    else:
                        expected_bus += ['USB HID', 'HID ONLINE', 'USB REMOVED', 'HID OFFLINE']
                if variant=='normal':
                    expected_bus += ['PCI EJECT', 'PCI REMOVED']
            identities = [list(map(int, lines[i+1].split())) for i,l in enumerate(lines) if l==b'USB HID']
            if (not 0<count<=64 or events!=expected_bus or
                    any(dev!=[0x627,1,2] for dev in identities)):
                raise ValueError((events, identities))
            record.update(pci_functions=count, bus_events=events, usb_vid_pid_protocol=identities)
        if entered:
            blob = bytes.fromhex(lines[lines.index(b'SUNLESS:KERNEL')-1].decode('ascii'))
            if variant == 'headless':
                areas = validate(blob, 0x2010000)
            else:
                areas, mode = validate_video(blob, 0x2010000)
                if graphics:
                    if mode[:2] != ((800, 600) if variant in ('small', 'reference-small') else (1024, 768)):
                        raise ValueError('wrong GOP resolution')
                    record.update(verify_frame(folder, report, lines, mode, interactive))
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
    parser.add_argument('--show', action='store_true', help='leave the VM window open until closed')
    parser.add_argument('--usb-cycles', type=int, default=2,
                        help='USB hotplug cycles per normal automated boot (2-100)')
    args = parser.parse_args()
    if not 2 <= args.usb_cycles <= 100:
        parser.error('expected 2-100 USB cycles')
    if args.show and args.test:
        parser.error('--show is for interactive viewing only')
    if args.image and args.test:
        parser.error('--test builds its own image')
    args.out.mkdir(parents=True, exist_ok=True)
    if not args.image:
        build(args.out)
    image = args.image or args.out/'sunless.img'
    if not image.is_file() or image.stat().st_size != 8388608:
        parser.error('expected an 8 MiB M17.6 image')
    digest = hashlib.sha256(image.read_bytes()).hexdigest()
    print('SHA256', digest, flush=True)
    if args.show:
        smoke(image, 1024, 1, 'normal', None, show=True)
        raise SystemExit(0)
    results = []
    if args.test or args.image:
        for ram, cpus in ((1024, 1), (2048, 2)):
            results.append(smoke(image, ram, cpus, 'normal', args.out/f'boot-{ram}.log', cycles=args.usb_cycles))
            if hashlib.sha256(image.read_bytes()).hexdigest() != digest:
                raise RuntimeError('image changed')
    if args.test:
        for variant in ('bad-version', 'bad-elf', 'bad-range', 'retry', 'exhaust', 'unhandled', 'small', 'bad-stride', 'headless', 'reference', 'reference-small', 'bad-usb', 'no-usb'):
            build(args.out/variant, variant)
            results.append(smoke(args.out/variant/'sunless.img', 1024, 1, variant,
                                 args.out/f'{variant}.log'))
        if results[0]['stride'] == next(r['stride'] for r in results if r['case']=='small'):
            raise ValueError('expected two distinct strides')
    if results:
        (args.out/'report.json').write_text(json.dumps(results, indent=2) + '\n', encoding='ascii')
