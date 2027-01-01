"""Reproducible, offline Sunless Desktop release candidate."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import zipfile

VERSION = 'M18.9-RC1'
NAME = 'Sunless-' + VERSION
IMAGES = ('desktop.img', 'desktop-small.img')
MODULES = ('native_boot', 'boot_contract', 'native_desktop', 'native_console',
           'native_data', 'interchange', 'sunapp', 'desktop_rc')
ENTRY = b'from desktop_rc import launch\nlaunch()\n'


def manifest(payload):
    return dict(version=VERSION, architecture='x86_64', firmware='UEFI',
                storage='desktop-v1.raw', memory_mib=2048,
                sha256={k: hashlib.sha256(v).hexdigest() for k,v in payload.items()})


def verify(archive):
    expected = set(IMAGES) | {m+'.py' for m in MODULES} | {
        'LICENSE','Native.slb','__main__.py','README.md','manifest.json'}
    if set(archive.namelist()) != expected or len(archive.namelist()) != len(expected):
        raise ValueError('unexpected, missing or duplicate RC entry')
    if any(i.file_size > 8388608 for i in archive.infolist()):
        raise ValueError('oversized RC entry')
    payload = {n: archive.read(n) for n in expected if n != 'manifest.json'}
    if any(len(payload[k]) != 8388608 for k in IMAGES) or payload['__main__.py'] != ENTRY:
        raise ValueError('invalid RC image or entry point')
    if json.loads(archive.read('manifest.json')) != manifest(payload):
        raise ValueError('RC manifest mismatch')
    return payload


def bundle(image, small, module, dest):
    root = Path(__file__).resolve().parents[1]
    def source(path):
        return path.read_bytes().replace(b'\r\n', b'\n')
    files = {m+'.py': source(root/'tools'/(m+'.py')) for m in MODULES}
    files.update({'__main__.py': ENTRY, 'LICENSE': source(root/'LICENSE'),
                  'Native.slb': module, 'README.md': source(root/'docs/roadmap/M18.9.md'),
                  IMAGES[0]: image.read_bytes(), IMAGES[1]: small.read_bytes()})
    files['manifest.json'] = json.dumps(manifest(files), sort_keys=True, indent=2).encode()+b'\n'
    with tempfile.TemporaryDirectory(dir=dest.parent) as temp:
        target = Path(temp)/dest.name
        with zipfile.ZipFile(target,'w') as archive:
            for name,data in sorted(files.items()):
                info = zipfile.ZipInfo(name)
                info.create_system = 3
                info.external_attr = 0o100644 << 16
                archive.writestr(info,data,compress_type=zipfile.ZIP_DEFLATED,compresslevel=9)
        with zipfile.ZipFile(target) as archive:
            verify(archive)
        target.replace(dest)


def accept(results):
    if [r['case'] for r in results] != ['desktop','desktop-small','desktop-usb']:
        raise ValueError('missing Desktop profile')
    for r in results:
        if (len(r['frames']) != 38 or r['events'] != 153 or r['data_views'] != 5
                or not r['tools_reopened'] or len(r['app_faults']) != 2):
            raise ValueError('incomplete replay '+r['case'])
    base,small,usb = results
    if (not all(base[k] for k in ('module_lifecycle','reopened','settings_restored'))
            or base['frames'] != usb['frames'] or base['sha256'] != usb['sha256']
            or base['sha256'] == small['sha256']):
        raise ValueError('inconsistent Desktop profiles')


def check(images, out):
    from native_desktop import desktop_check
    from native_console import hardware
    import subprocess
    import time
    try:
        host = hardware()
    except (OSError, subprocess.SubprocessError, UnicodeError, IndexError):
        host = dict(execution='QEMU TCG',reference_host=None,physical_boot_verified=False)
    results = []
    for case in ('desktop','desktop-small','desktop-usb'):
        start = time.monotonic()
        result = desktop_check(images[int(case=='desktop-small')],out,case)
        result['test_ms'] = round((time.monotonic()-start)*1000)
        results.append(result)
    accept(results)
    return dict(version=VERSION,host=host,profiles=results,passed=True)


def launch():
    import argparse
    parser = argparse.ArgumentParser(add_help=False,allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group()
    for flag in ('--verify','--small','--check-rc','--version'):
        modes.add_argument(flag,action='store_true')
    options, rest = parser.parse_known_args()
    if any(a.split('=')[0] in ('--build','--image','--out') for a in rest):
        parser.error('use the source tree to build images')
    if rest and (options.verify or options.version or options.check_rc or
                 (options.small and any(a.split('=')[0] in ('--check','--list','--import','--export') for a in rest))):
        parser.error('incompatible RC options')
    try:
        with zipfile.ZipFile(sys.argv[0]) as z:
            files = verify(z)
    except (ValueError,OSError,zipfile.BadZipFile) as exc:
        raise SystemExit('Desktop integrity check failed: '+str(exc)) from exc
    if options.version or options.verify:
        print(VERSION if options.version else json.dumps(manifest(files),indent=2,sort_keys=True))
        return
    with tempfile.TemporaryDirectory() as td:
        images = [Path(td)/name for name in IMAGES]
        for path in images:
            path.write_bytes(files[path.name])
        if options.check_rc:
            out = Path(tempfile.mkdtemp(prefix=NAME+'-check-',dir=Path.cwd()))
            print(out,flush=True)
            result = check(images,out)
            result['package_sha256'] = hashlib.sha256(Path(sys.argv[0]).read_bytes()).hexdigest()
            (out/'rc-report.json').write_text(json.dumps(result,indent=2)+'\n',encoding='ascii')
            print(VERSION,'PASS',flush=True)
            return
        from native_desktop import main
        sys.argv[1:] = rest+['--image',str(images[int(options.small)])]
        main()
