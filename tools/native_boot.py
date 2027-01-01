"""Build the freestanding M18.7 VM fixture with Zig 0.13's Clang and LLD."""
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
import zlib

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'native'


def run(*args):
    sp.run(args, check=True, timeout=60)


def audit_kernel(elf):
    """Check the final linked ELF64 before injecting negative test fixtures."""
    ph, sh = struct.unpack_from('<QQ', elf, 32)
    phsize, phnum, shsize, shnum = struct.unpack_from('<HHHH', elf, 54)
    if phsize!=56 or shsize!=64 or not shnum or phnum!=2:
        raise ValueError('kernel table layout')
    for i in range(phnum):
        if struct.unpack_from('<I',elf,ph+i*phsize)[0]!=1:
            raise ValueError('expected only static load segments')
    found = False
    for i in range(shnum):
        _,kind,_,_,offset,size,_,_,_,step = struct.unpack_from('<IIQQQQIIQQ',elf,sh+i*shsize)
        if kind in (4,6,9,11):
            raise ValueError('dynamic dependency or unresolved relocations')
        if kind==2:
            if step!=24 or size<step or size%step or offset+size>len(elf):
                raise ValueError('kernel symbol table')
            found = True
            for pos in range(offset+step,offset+size,step):
                if not struct.unpack_from('<H',elf,pos+6)[0]:
                    raise ValueError('undefined kernel symbol')
    if not found:
        raise ValueError('missing kernel symbols')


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
             '-std=c17', '-Wall', '-Wextra', '-Werror']
    kernel_flags = ['-DUNEXPECTED_FAULT'] if variant == 'unhandled' else []
    if variant in ('desktop','desktop-small'):
        flags.append('-DDESKTOP_WM')
    if variant == 'console':
        flags.append('-DCONSOLE_RC')
    if variant in ('reference', 'reference-small'):
        kernel_flags.append('-DSTATIC_REFERENCE')
    if variant == 'hal-test':
        kernel_flags.append('-DTEST_HAL')
    if variant == 'task-live':
        kernel_flags.append('-DLIVE_TASK')
    if variant == 'save-test':
        kernel_flags.append('-DTEST_SAVE')
    if variant == 'interrupted':
        kernel_flags.append('-DINTERRUPT_SAVE')
    if variant == 'bad-usb':
        kernel_flags.append('-DBAD_USB')
    # A separate static user image, without access to any kernel symbol.
    for src, name in ((SRC/'vm/guest.c','user'),(SRC/'libc/string.c','user-string')):
        run(zig, '-cc1', '-triple', 'x86_64-unknown-none-elf', *flags, '-Oz',
            '-mrelocation-model', 'pic', '-I', SRC/'libc', src, '-o', out/(name+'.o'))
    run(zig, 'ld.lld', '--oformat=binary', '-T', SRC/'vm/user.ld', out/'user.o',
        out/'user-string.o', '-o', out/'vm.bin')
    fixture = bytes.fromhex((ROOT/'examples/native/Native.slb.hex').read_text('ascii'))
    if len(fixture)>4096:
        raise ValueError('oversized fixture')
    (out/'vm_image.inc').write_text(''.join(
        'static const Byte '+name+'[]={'+','.join(map(str, blob))+'};\n'
        for name,blob in [('vm_code',(out/'vm.bin').read_bytes()),('example_slb',fixture)]),
        encoding='ascii')
    objects = []
    for src in (SRC/'kernel.c', SRC/'libc/string.c', ROOT/'runtime/frame.c', ROOT/'runtime/window.c', ROOT/'runtime/save.c'):
        obj = out/(src.stem+'.o')
        run(zig, '-cc1', '-triple', 'x86_64-unknown-none-elf', *flags, *kernel_flags,
            '-Oz', '-I', SRC/'libc', '-I', out, src, '-o', obj)
        objects.append(obj)
    desktop_link = ['--defsym=desktop_build=1'] if '-DDESKTOP_WM' in flags else []
    run(zig, 'ld.lld', *desktop_link, '-T', SRC/'kernel.ld', '-z', 'max-page-size=4096',
        *objects, '-o', out/'kernel.elf')
    elf = bytearray((out/'kernel.elf').read_bytes())
    audit_kernel(elf)
    if variant == 'bad-elf':
        elf[68] = 7  # writable + executable
    (out/'kernel.inc').write_text('_Alignas(8) static const Byte kernel_image[] = {' +
                                  ','.join(map(str, elf)) + '};\n', encoding='ascii')
    define = {'bad-version': ['-DBAD_VERSION'], 'bad-range': ['-DBAD_RANGE'],
              'desktop-small': ['-DSMALL_MODE'], 'small': ['-DSMALL_MODE'], 'reference-small': ['-DSMALL_MODE'], 'bad-stride': ['-DBAD_STRIDE'],
              'retry': ['-DSTALE_KEYS=2'], 'exhaust': ['-DSTALE_KEYS=3']}.get(variant, [])
    run(zig, '-cc1', '-triple', 'x86_64-pc-windows-msvc', *flags, '-Os', '-I', out,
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


RECOVERY = {'seed': None, 'interrupted': 1, 'recover': 1, 'reopen': 2, 'corrupt': -1}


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
            def wait(predicate, label, timeout=10):
                deadline = time.monotonic()+timeout
                data = b''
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

            if callable(variant):
                variant(request,wait,folder)
                request('quit')
                vm.wait(timeout=5)
                return vm
            marker = b'SUNLESS:INPUT' if interactive else b'SUNLESS:FRAME'
            wait(lambda data: marker in data.splitlines(), marker)
            request('screendump', filename='frame.ppm')
            if variant in RECOVERY:
                current = RECOVERY[variant]
                marker = (b'SAVE EMPTY' if current is None else b'SAVE DAMAGED' if current==-1
                          else b'SAVE RESTORED\r\n%d ' % current)
                wait(lambda d: marker in d, marker)
                if variant in ('seed','interrupted','recover'):
                    for code in ('tab','ret'):
                        for down in (True,False):
                            event = dict(type='key', data=dict(down=down,key=dict(type='qcode',data=code)))
                            request('input-send-event', events=[event])
                    if variant=='interrupted':
                        wait(lambda d: b'SAVE INTERRUPTED' in d, 'flush before publication')
                        vm.kill()
                        vm.wait(timeout=5)
                        return vm
                    wait(lambda d: b'SAVE COMMITTED' in d, 'save')
            elif interactive:
                replay(request, wait)
                if variant=='task-live':
                    wait(lambda d: b'TASK REAPED' in d, 'user task cleanup')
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


def chunk(tag, payload):
    return struct.pack('>I', len(payload))+tag+payload+struct.pack('>I', zlib.crc32(tag+payload))

def save_rgb(name, rgb, w, h):
    rows = b''.join(b'\0'+rgb[i:i+w*3] for i in range(0, len(rgb), w*3))
    png = (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
           chunk(b'IDAT', zlib.compress(rows, 9))+chunk(b'IEND', b''))
    name.write_bytes(png)
    return hashlib.sha256(rgb).hexdigest()


def verify_frame(folder, report, lines, mode, interactive):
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

    # Known RGB captures are independent of the guest's rolling digest.
    golden = {(1024, 768): '5991a254678882fab0a5a5a7d1df4cef7682be922737dca72fcc37160b6108b2',
              (800, 600): '49d1b68937425f81fb9bbf7077e09057ee511f3f8c693ee905931809b11405ed'}
    def save(name, rgb):
        return save_rgb(name, rgb, w, h)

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
    approved = {800: ['efafe567f9f7f738f143acfe3622b739dd0c548ae2bd387b14700a2fa721ff7d',
           'ba18e702b45c51042d5faa676de2f7e04ce4c1fd9417dd4a00271e00f3a94efc',
           'c378af8c7eaa380a639df230e3211cd8f4affcb88074f406147a939f477564f4',
           'b445c11f262c54bcce1ccb81dbd0f5a355572f3506b2c3354f0cfa9d5aa33784',
           'b99fb95c6f331d03bdae19730aca42963dbb7ccea548d23b581e617726bf5aff',
           '965e837cb324616d4bae7678c81688e9076315544b879c7d27cf11473053c52b'],
     1024: ['080530e3130629d7ded367fa1cdf91fba3febea7a496478d76d393351bdeff1d',
            '20b7c9364cf02c7f29436fe93f43653bda85738d241928a411696d4842990bd7',
            '48d7b7d92a3ae8a6275f59eb6e01456fd60d885b56421383aa193ae566d1cfea',
            'e77b67bbe0cfc9a08031411d9bffdef524f975484bc02c6f0edd0bf90dd7e0b4',
            'd4e583a5f636486063025111290fc009cf3c79cda3fc9058e9a70a64e74d0af4',
            '17350accd27dfab2624df754f93d8229e434950561f23391fb23600c0cb545a2']}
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


SLOT = 1+8*1024*1024//512
DISK_BYTES = (1+8*SLOT)*512
LABEL = b'SUNLESS-SAVE-V1'+bytes(1)


def create_disk(path):
    with path.open('xb') as disk:
        disk.truncate(DISK_BYTES)
        disk.write(LABEL)
        for scope in range(4):
            header = struct.pack('<IIQ', 0x31465353, scope, 1)+bytes(492)
            checksum = 2166136261
            for b in header:
                checksum = ((checksum ^ b)*16777619) & 0xffffffff
            disk.seek((1+scope*2*SLOT)*512)
            disk.write(header+struct.pack('<I', checksum))


def sound_cases(image, out):
    cue = b'SFX1'+struct.pack('<HH',800,25)
    for name, blob, ticks in (
        ('tone',cue,25), ('cancel',cue,5), ('silent',None,0),
        ('truncated',cue[:7],0), ('bad-magic',b'!'+cue[1:],0),
        ('too-long',cue[:6]+b'\xff\xff',0), ('bad-frequency',cue[:4]+bytes(4),0),
        ('oversize',cue+bytes(4096),0)):
        case = 'audio-'+name
        path = out/(case+'.log')
        lines = smoke(image,1024,1,case,path,sound=blob,cancel=int(name=='cancel'))
        record = dict(case=case,ticks=ticks)
        if blob is not None:
            status, value, pages = map(int,lines[lines.index(b'SFX RESULT')+1].split())
            if (status,value,pages) != ((0,1639200,0) if ticks else (1,0,0)):
                raise ValueError((case,lines))
            record.update(status=status,pages_after=pages)
        if ticks:
            if lines[-2]!=b'SFX STOP' or int(lines[-1])!=ticks:
                raise ValueError(lines)
            record.update(measure_sound(path.with_suffix('.wav'),ticks))
        elif lines[-1]!=b'SFX SILENT':
            raise ValueError(lines)
        print(case,record,flush=True)
        yield record


def measure_sound(path,ticks):
    # QEMU debug-exit can leave both RIFF sizes unset. Preserve all PCM bytes.
    data = bytearray(path.read_bytes())
    if (data[:4]!=b'RIFF' or data[8:16]!=b'WAVEfmt ' or data[36:40]!=b'data'
            or struct.unpack_from('<HHIIHH',data,20)!=(1,2,44100,176400,4,16)
            or len(data)%4):
        raise ValueError('unexpected QEMU WAV format')
    struct.pack_into('<I',data,4,len(data)-8)
    struct.pack_into('<I',data,40,len(data)-44)
    samples = [x for x,y in struct.iter_unpack('<hh',data[44:])]
    ms = len(samples)*1000/44100
    if abs(ms-ticks*10)>max(25,ticks*3):
        raise ValueError(('tone duration',ms))
    crossings = sum(a<0<=b for a,b in zip(samples,samples[1:]))
    hz = crossings*1000/ms
    if not 740<hz<860:
        raise ValueError(('tone frequency',hz))
    path.write_bytes(data)
    return dict(measured_ms=round(ms,2),measured_hz=round(hz,2))


def vm_report(lines,external):
    source,status,raw,steps,slices,pages=map(int,lines[lines.index(b'SUNLESS:VM')+1].split())
    value=raw if raw<2**31 else raw-2**32
    if not 0<=status<=10 or source!=int(external) or pages or not 1<=slices<=64 or not 0<=steps<=100000:
        raise ValueError('VM transport or cleanup failure')
    if not external and (status or value!=385 or steps!=195):
        raise ValueError('VM reference mismatch')
    return dict(status=status,result=value,steps=steps,slices=slices,pages_after=pages)


INSTALL_TAG = b'SUNLESS-EMPTY-1'
IMAGE_BYTES = 8388608


def install_system(image,out,publish=False):
    """Cold boot only the guest-written bytes, with fresh OVMF variables."""
    dest = out/'installed.img'
    if publish and (dest.exists() or dest.is_symlink()):
        raise FileExistsError(dest)
    payload = smoke(image,1024,1,'install',out/'install.log',install='install')
    digest = hashlib.sha256(payload).hexdigest()
    if digest!=hashlib.sha256(image.read_bytes()).hexdigest():
        raise ValueError('Live source changed')
    with tempfile.TemporaryDirectory(dir=out) as temp:
        candidate = Path(temp)/'system.img'
        candidate.write_bytes(payload)
        boot = smoke(candidate,1024,1,'normal',out/'installed.log')
        boot.update(case='installed',live_attached=False,fresh_firmware=True)
        if boot['sha256']!=digest:
            raise ValueError('installed system changed')
        if publish:
            # Exclusive publication on the same filesystem, never replace a file.
            if os.name=='nt':
                os.rename(candidate,dest)  # Windows refuses an existing destination.
            else:
                os.link(candidate,dest)
            print('Installed and booted',dest,flush=True)
    return [dict(case='install',sha256=digest,verified_bytes=len(payload),reset=True),boot]


def install_cases(image,out):
    live = smoke(image,1024,1,'normal',out/'live.log',live=True)
    live.update(case='live',medium='usb',readonly=True)
    yield live
    for case in ('label','size','occupied','readonly','interrupt'):
        smoke(image,1024,1,case,out/f'install-{case}.log',install=case)
        yield dict(case='install-'+case,bootable=False,unchanged=case!='interrupt')
    result = install_system(image,out)
    if result[1]['rgb_sha256']!=live['rgb_sha256']:
        raise ValueError('Live and installed screens differ')
    yield from result


def install_run(cmd,folder,case,report):
    # All writable drives are fresh files inside the private temporary directory.
    target = folder/'target.img'
    blank = bytearray(IMAGE_BYTES)
    blank[:len(INSTALL_TAG)] = INSTALL_TAG
    if case=='label':
        blank[0] ^= 1
    if case=='occupied':
        blank[-1] = 1
    if case=='size':
        del blank[-512:]
    target.write_bytes(blank)
    mode = 2 if case=='interrupt' else 1
    (folder/'mode').write_bytes(bytes([mode]))
    cmd += ['-fw_cfg','name=opt/sunless/ins,file=mode',
            '-drive','if=none,id=mirror,readonly=on,format=raw,file=disk.img',
            '-device','virtio-blk-pci,drive=mirror,addr=08.0,disable-modern=on',
            '-drive','if=none,id=target,format=raw,file=target.img',
            '-device','virtio-blk-pci,drive=target,addr=0a.0,disable-modern=on']
    if case=='readonly':
        cmd[-3] += ',readonly=on'
    vm = sp.run(cmd,cwd=folder,timeout=90)
    log = (folder/'serial.log').read_bytes()
    report.write_bytes(log)
    actual = target.read_bytes()
    if case=='install':
        if (vm.returncode!=0 or b'INSTALL VERIFIED' not in log.splitlines()
                or actual!=(folder/'disk.img').read_bytes()):
            raise RuntimeError((case,vm.returncode,log[-200:]))
        return actual
    if vm.returncode!=19:
        raise RuntimeError((case,vm.returncode,log[-160:]))
    if case=='interrupt':
        if b'INSTALL INTERRUPTED' not in log or actual[:512]!=blank[:512] or actual==blank:
            raise RuntimeError('invalid interruption state')
    elif b'INSTALL REFUSED' not in log or actual!=blank:
        raise RuntimeError('installation target changed')
    return None


def smoke(image, ram, cpus, variant, report, show=False, cycles=2, storage=None, module=None, sound=None, cancel=None, driver="sdl",
          live=False, install=None, console=None, desktop=None):
    from boot_contract import validate, validate_video
    qemu = os.environ.get('QEMU', 'qemu-system-x86_64')
    code = Path(os.environ.get('OVMF_CODE', '/usr/share/OVMF/OVMF_CODE_4M.fd')).resolve()
    template = Path(os.environ.get('OVMF_VARS', '/usr/share/OVMF/OVMF_VARS_4M.fd')).resolve()
    if not shutil.which(qemu):
        raise SystemExit('Set QEMU to qemu-system-x86_64')
    if not all(p.is_file() for p in (code, template, image)):
        raise SystemExit('Check OVMF_CODE, OVMF_VARS and the image path')
    # Keep QEMU drive names relative even under Windows paths with accents.
    parent = storage.parent if storage is not None else None
    with tempfile.TemporaryDirectory(dir=parent) as temp:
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
        if live or install is not None:
            cmd[cmd.index('if=virtio,format=raw,readonly=on,file=disk.img')] = 'if=none,id=live,format=raw,readonly=on,file=disk.img'
            cmd += ['-boot','strict=on','-device','usb-ehci,id=media,addr=07.0',
                    '-device','usb-storage,bus=media.0,drive=live,bootindex=1']
        if install is not None:
            return install_run(cmd,folder,install,report)
        if variant != 'no-usb':
            cmd += ['-global', 'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off',
                    '-device','pcie-root-port,id=rp,chassis=1,slot=1',
                    '-device', 'qemu-xhci,id=xhci,bus=rp,p2=4,p3=4']
        if storage is None:
            storage = folder/'saves.raw'
            create_disk(storage)
        if storage.is_symlink() or not storage.is_file() or storage.stat().st_size != DISK_BYTES:
            raise ValueError('invalid save image')
        with storage.open('rb') as f:
            if f.read(16)!=LABEL:
                raise ValueError('unrecognized save image')
        cmd += ['-drive', 'if=none,id=save,format=raw,file='+os.path.relpath(storage,folder).replace(',', ',,'),
                '-device', 'virtio-blk-pci,drive=save,addr=09.0,disable-modern=on']
        if desktop is not None:
            return desktop(cmd,folder)
        if console is not None:
            return console(cmd,folder)
        if sound is not None:
            (folder/'input.sfx').write_bytes(sound)
            backend = 'wav,id=out,path=signal.wav' if cancel is not None else driver+',id=out'
            cmd += ['-audiodev',backend,'-machine','pcspk-audiodev=out',
                    '-fw_cfg','name=opt/sunless/sfx,file=input.sfx']
        if cancel is not None:
            (folder/'check').write_bytes(bytes([cancel]))
            cmd += ['-fw_cfg','name=opt/sunless/chk,file=check']
            vm = sp.run(cmd,cwd=folder,timeout=30)
            log = (folder/'serial.log').read_bytes()
            report.write_bytes(log)
            if vm.returncode!=3:
                raise RuntimeError((vm.returncode,log[-200:]))
            if sound is not None:
                wave = folder/'signal.wav'
                if b'SFX STOP' in log:
                    shutil.copyfile(wave,report.with_suffix('.wav'))
                elif wave.exists() and wave.stat().st_size>44:
                    raise ValueError('unexpected sound')
            return log.splitlines()[-4:]
        if module is not None:
            (folder/'input.slb').write_bytes(module)
            cmd += ['-fw_cfg','name=opt/sunless/slb,file=input.slb']
            vm=sp.run(cmd,cwd=folder,timeout=30)
            log=(folder/'serial.log').read_bytes()
            report.write_bytes(log)
            if vm.returncode!=3:
                raise RuntimeError(('VM exit',vm.returncode,log[-200:]))
            return dict(case=variant,vm=vm_report(log.splitlines(),True),
                        module_sha256=hashlib.sha256(module).hexdigest())
        if show:
            cmd += ['-device', 'usb-mouse,bus=xhci.0,port=1']
            index = cmd.index('-display')
            del cmd[index:index+2]
            sp.run(cmd, cwd=folder, check=True)
            return
        try:
            if variant == 'headless':
                cmd += ['-vga', 'none']
            interactive = variant in ('normal', 'retry', 'small', 'bad-usb', 'no-usb', 'save-test', 'task-live', 'hal-test')
            graphics = interactive or variant in ('reference', 'reference-small')
            if variant in RECOVERY:
                vm = capture(cmd,folder,True,variant,cycles)
                if (vm.returncode!=0)!=(variant=='interrupted'):
                    raise RuntimeError('unexpected recovery exit')
                raw = (folder/'frame.ppm').read_bytes().split(b'\n',3)[3]
                if len(raw)!=1024*768*3:
                    raise RuntimeError('invalid recovery frame')
                return dict(case=variant, restored=RECOVERY[variant],
                            rgb_sha256=save_rgb(report.with_suffix('.png'),raw,1024,768),
                            events=[l.decode() for l in (folder/'serial.log').read_bytes().splitlines()
                                    if l.startswith(b'SAVE ')])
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
            expected.extend([b'SUNLESS:TASKS',b'SUNLESS:ISOLATED',b'SUNLESS:VM'])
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
        if variant=='hal-test':
            if b'179 HAL' not in lines or b'HAL VERIFIED' not in lines:
                raise RuntimeError('missing HAL conformance')
            record['hal_verified']=True
        if variant=='task-live':
            if not lines.index(b'TASK BUSY') < lines.index(b'UI 1000') < lines.index(b'TASK REAPED'):
                raise RuntimeError('UI response outside load window')
            record['ui_during_preemption']=True
        if interactive:
            saves = [l.decode() for l in lines if l.startswith(b'SAVE ')]
            if saves != ['SAVE EMPTY']+['SAVE COMMITTED']*3:
                raise ValueError(saves)
            if variant=='save-test':
                if b'STORE VERIFIED' not in lines:
                    raise RuntimeError('storage checks not executed')
                record['quota_and_isolation'] = True
            record.update(storage=saves)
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
            record.update(vm=vm_report(lines, False))
            begin = lines.index(b'SUNLESS:TASKS')+1
            cases = lines[begin:lines.index(b'SUNLESS:ISOLATED')]
            expected_faults = [(32,0),(14,5),(14,7),(14,21),(14,6),(14,4),(13,0),(14,21),(7,0)]
            if len(cases)!=len(expected_faults):
                raise ValueError('missing task case')
            trials = []
            for line, fault in zip(cases,expected_faults):
                v,err,preempt,delay,elapsed,done,pages = map(int,line.split())
                if ((v,err)!=fault or pages or done!=(7 if v==32 else 3) or
                        (v==32 and preempt!=4) or not 0<=delay<=elapsed<120):
                    raise ValueError(('scheduler',line))
                trials.append(dict(vector=v,error=err,preemptions=preempt,max_ready_ticks=delay,
                                   elapsed_ticks=elapsed,completed_mask=done,pages_after=pages))
            record['tasks']=trials
            print('Ring 3 isolation:',len(trials),'trials, max ready ticks:',
                  max(trial['max_ready_ticks'] for trial in trials))
            record.update(irq0=ticks, monotonic_ns=ns, wakeups=wakes, periodic=periodic)
            print('IRQ0', ticks, 'monotonic ns', ns, 'wakeups', wakes)
        print(variant, ram, cpus, 'OK', flush=True)
        return record


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=ROOT/'.tmp/native')
    parser.add_argument('--test', action='store_true')
    parser.add_argument('--hal-check', action='store_true', help='run an existing HAL conformance image')
    parser.add_argument('--image', type=Path, help='test an existing VM image without compiling')
    parser.add_argument('--sound-check',action='store_true',help='verify speaker output using WAV capture')
    parser.add_argument('--sound',nargs=2,type=int,metavar=('HZ','MS'),help='enable short tones with --show')
    parser.add_argument('--audio-driver',choices=('sdl','pa','alsa','dsound','coreaudio','pipewire'),default='sdl')
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument('--live',action='store_true',help='boot read-only USB with disposable saves')
    modes.add_argument('--install',action='store_true',help='install to a new installed.img and cold boot it')
    modes.add_argument('--install-check',action='store_true',help='exercise disposable installation cases')
    parser.add_argument('--module', type=Path, help='execute a pure SLB4 Main in QEMU')
    parser.add_argument('--show', action='store_true', help='leave the VM window open until closed')
    parser.add_argument('--usb-cycles', type=int, default=2,
                        help='USB hotplug cycles per normal automated boot (2-100)')
    args = parser.parse_args()
    if args.live or args.install or args.install_check:
        if args.module or args.test or args.hal_check or args.sound_check or (args.show and args.install_check):
            parser.error('choose one boot mode')
        if args.live:
            args.show = True
    if args.sound_check and (args.test or args.module or args.show or args.hal_check):
        parser.error('--sound-check runs independently')
    cue = None
    if args.sound:
        hz, ms = args.sound
        if not args.show or not 120<=hz<=3000 or not 20<=ms<=500 or ms%10:
            parser.error('--sound needs --show, 120-3000 Hz and 20-500 ms in 10 ms steps')
        cue = b'SFX1'+struct.pack('<HH',hz,ms//10)
    if args.module and (args.show or args.test or args.hal_check):
        parser.error('--module requires a normal image and exclusive execution')
    if not 2 <= args.usb_cycles <= 100:
        parser.error('expected 2-100 USB cycles')
    if args.hal_check and (not args.image or args.show or args.test):
        parser.error('--hal-check requires --image with the conformance build')
    if args.show and args.test:
        parser.error('--show is for interactive viewing only')
    if args.image and args.test:
        parser.error('--test builds its own image')
    args.out.mkdir(parents=True, exist_ok=True)
    if not args.image:
        build(args.out)
    image = args.image or args.out/'sunless.img'
    if not image.is_file() or image.stat().st_size != 8388608:
        parser.error('expected an 8 MiB Sunless image')
    digest = hashlib.sha256(image.read_bytes()).hexdigest()
    print('SHA256', digest, flush=True)
    if args.install:
        dest = args.out/'installed.img'
        if dest.exists() or dest.is_symlink():
            parser.error('installed.img exists, choose a fresh --out directory')
        records = install_system(image,args.out,publish=True)
        (args.out/'install.json').write_text(json.dumps(records,indent=2)+'\n',encoding='ascii')
        if not args.show:
            raise SystemExit(0)
        image = dest
    if args.module:
        with args.module.open('rb') as src:
            blob = src.read(4097)
        if not 1 <= len(blob) <= 4096:
            parser.error('expected 1-4096 bytes of SLB4')
        record = smoke(image,1024,1,'vm',args.out/'vm.log',module=blob)
        status = record['vm']['status']
        record['reason'] = ('ok','format','hash','policy','flow','steps','depth',
                            'overflow','zero','resource','fault')[status]
        details = json.dumps(record, indent=2)
        (args.out/'vm.json').write_text(details + '\n', encoding='ascii')
        print(details)
        raise SystemExit(int(status != 0))
    if args.show:
        storage = args.out/'saves.raw'
        if args.live:
            storage = None
        elif not storage.exists():
            create_disk(storage)
        smoke(image, 1024, 1, 'normal', None, show=True, storage=storage, sound=cue, driver=args.audio_driver, live=args.live)
        raise SystemExit(0)
    results = []
    if args.install_check:
        results.extend(install_cases(image,args.out))
    elif args.sound_check:
        results.extend(sound_cases(image,args.out))
    elif args.hal_check:
        results.append(smoke(image,1024,1,'hal-test',args.out/'hal-test.log'))
    elif args.test or args.image:
        for ram, cpus in ((1024, 1), (2048, 2)):
            results.append(smoke(image, ram, cpus, 'normal', args.out/f'boot-{ram}.log', cycles=args.usb_cycles))
            if hashlib.sha256(image.read_bytes()).hexdigest() != digest:
                raise RuntimeError('image changed')
    if args.test:
        for variant in ('bad-version', 'bad-elf', 'bad-range', 'retry', 'exhaust', 'unhandled', 'small', 'bad-stride', 'headless', 'reference', 'reference-small', 'bad-usb', 'no-usb', 'save-test', 'task-live', 'hal-test'):
            build(args.out/variant, variant)
            results.append(smoke(args.out/variant/'sunless.img', 1024, 1, variant,
                                 args.out/f'{variant}.log'))
        if results[0]['stride'] == next(r['stride'] for r in results if r['case']=='small'):
            raise ValueError('expected two distinct strides')
        build(args.out/'interrupted','interrupted')
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'próba, mentés'/'recovery.raw'
            path.parent.mkdir()
            create_disk(path)
            for case in RECOVERY:
                if case=='corrupt':
                    with path.open('r+b') as f:
                        for sector in (1,1+SLOT):
                            f.seek(512*sector)
                            f.write(bytes(512))
                    before = hashlib.sha256(path.read_bytes()).digest()
                boot = args.out/'interrupted/sunless.img' if case=='interrupted' else image
                r = smoke(boot,1024,1,case,args.out/f'{case}.log',storage=path)
                if case=='corrupt' and hashlib.sha256(path.read_bytes()).digest()!=before:
                    raise RuntimeError('damaged disk modified')
                if case in ('recover','interrupted') and r['rgb_sha256']!=results[0]['scene_hashes'][2]:
                    raise RuntimeError('recovered pixels differ')
                if case=='interrupted':
                    with path.open('rb') as f:
                        f.seek(2*512)
                        if f.read(1)!=bytes([2]):
                            raise RuntimeError('missing interrupted payload')
                if case=='reopen' and r['rgb_sha256']!='a7ece17c448c050d3d2ca359225b5d3532e6caf73840ed52624ebec3a0a756d9':
                    raise RuntimeError('stale selection')
                print(case,r['events'],flush=True)
                results.append(r)
        results.extend(sound_cases(image,args.out))
        results.extend(install_cases(image,args.out))
        from native_console import console_cases
        build(args.out/'console','console')
        results.extend(console_cases(args.out/'console/sunless.img',args.out))
        from native_desktop import desktop_check
        for variant in ('desktop','desktop-small'):
            build(args.out/variant,variant)
            results.append(desktop_check(args.out/variant/'sunless.img',args.out,variant))
        results.append(desktop_check(args.out/'desktop/sunless.img',args.out,'desktop-usb'))
        from native_vm_cases import cases
        for name, blob, status, value, steps in cases():
            r = smoke(image,1024,1,name,args.out/f'{name}.log',module=blob)
            vm = r['vm']
            if (vm['status'] != status or vm['result'] != value or
                    (steps is not None and vm['steps'] != steps)):
                raise ValueError(r)
            results.append(r)
    if results:
        (args.out/'report.json').write_text(json.dumps(results, indent=2) + '\n', encoding='ascii')
