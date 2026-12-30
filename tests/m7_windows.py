"""Native Windows acceptance run. --linux-control exercises only portable checks."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from check_bundle import pack

SEED = ROOT / 'compiler_sun/driver.slb'
REFERENCE = ROOT / 'docs/agent/m6-emit-0.7.0.json'


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_pe(path):
    image = path.read_bytes()
    require(len(image) >= 64 and image[:2] == b'MZ', 'missing DOS header')
    offset, = struct.unpack_from('<I', image, 60)
    require(64 <= offset <= len(image)-96 and image[offset:offset+4] == b'PE\0\0', 'missing PE header')
    machine, sections, _, _, _, size, flags = struct.unpack_from('<HHIIIHH', image, offset+4)
    require(machine == 0x8664 and flags & 2 and not flags & 0x2000, 'expected x64 executable')
    start = offset + 24
    require(sections and size >= 112 and start+size+40*sections <= len(image), 'truncated image')
    require(struct.unpack_from('<H', image, start)[0] == 0x20b and
            struct.unpack_from('<H', image, start+68)[0] == 3, 'expected PE32+ console image')


def run(*args, expected=0, **kwargs):
    p = subprocess.run(args, capture_output=True, timeout=600, **kwargs)
    require(p.returncode == expected, (args, p.returncode, p.stdout[:300], p.stderr[:800]))
    require(b'Sanitizer' not in p.stderr and b'runtime error:' not in p.stderr, args)
    return p


def build(vm, driver, source, out, root=None):
    cmd = [sys.executable, ROOT/'tools/sunlessc.py', '--vm', vm, '--driver', driver, source, out]
    if root:
        cmd.extend(['--root',root])
    run(*cmd)
    require(run(vm, 'verify', out).stdout == b'OK SLB4\n', out)


def corpus(vm, driver, ref, work):
    data = work/'data'
    data.mkdir()
    for project in ('assets','resource'):
        for item in (ROOT/'examples'/project/'data').iterdir():
            shutil.copyfile(item, data/item.name)
    files = {f.relative_to(ROOT/'examples').with_suffix('').as_posix():f
             for f in (ROOT/'examples').rglob('*.sun')}
    # Dedicated test-loop, test-scenes, test-collision, test-physics3d, test-animation, test-effects and test-navigation targets compile these against the standalone VM.
    for module in ('GameLoop', 'FixedGame', 'FixedDemo', 'LoopDemo', 'Transform', 'Scenes', 'SceneDemo',
                   'Collision2D', 'SceneCollision', 'TileGrid', 'CollisionDemo',
                   'Collision3D', 'Terrain3D', 'Character3D', 'PhysicsDemo',
                   'Animation', 'Tween', 'AnimatedScene', 'AnimationProbe', 'AnimationDemo',
                   'MathMage', 'MageRules', 'MageBook', 'MageArt',  # test-math-mage
                   'Effects', 'Sigil', 'EffectDraw', 'EffectProbe', 'SpellDemo',
                   'TextField', 'Controls', 'Interface', 'Widgets', 'WidgetDemo', 'WidgetChecks', 'Voxels', 'VoxelMesh', 'VoxelSave', 'VoxelDemo', 'Frontier', 'Navigation', 'NavigationDemo'):
        require(files.pop('engine/src/' + module, None) is not None, 'missing ' + module)
    # test-templates compares the two compiler paths and checks both packages.
    for name in ('templates/game/Lamps', 'templates/desktop/Tasks'):
        require(files.pop(name, None) is not None, 'missing ' + name)
    # The M8 interactive demo has its own bounded physics and GDI checks.
    require(files.pop('engine3d/Azarisz3D', None) is not None, 'missing Azarisz3D')
    require(files.pop('engine3d/SanctumTerrain', None) is not None, 'missing SanctumTerrain')
    require(files.pop('engine2d/azarisz', None) is not None, 'missing AZARISZ')
    require(files.pop('engine2d/Arena', None) is not None, 'missing Arena')
    require(files.pop('engine2d/SpriteDemo', None) is not None, 'missing SpriteDemo')
    require(files.pop('engine2d/WorldDemo', None) is not None, 'missing WorldDemo')
    require(files.pop('engine2d/SurvivorDemo', None) is not None, 'missing SurvivorDemo')
    require(files.pop('engine2d/ShooterDemo', None) is not None, 'missing ShooterDemo')
    require(files.pop('engine2d/RaycasterDemo', None) is not None, 'missing RaycasterDemo')
    require(files.pop('engine2d/AudioDemo', None) is not None, 'missing AudioDemo')
    for module in ('PlatformerDemo','Platform','Particles','Sound'):
        require(files.pop('engine2d/'+module, None) is not None, 'missing '+module)
    names = {row['source'] for row in ref['cases']}
    require(len(names) == len(ref['cases']) == 37 and
            names == files.keys() - set(ref['imports']) and len(files) == 42, 'example inventory')
    runs = 0
    results = {}
    for i, row in enumerate(ref['cases']):
        name = row['source']
        root = ROOT/'examples/project' if name.startswith('project/Engine/') else None
        module = work/f'example{i}.slb'
        require(hashlib.sha256(pack(files[name],root)).hexdigest() == row['input'], (name,'input'))
        build(vm, driver, files[name], module, root)
        results[name] = digest(module)
        require(results[name] == row['reference'] == row['sunless'], (name,'SLB4'))
        for case in row['runs']:
            out = work/f'run{runs}'
            out.mkdir()
            p = run(vm, '--allow','console.write','--allow-read',data,'--allow-write',out,
                    'exec',module,*case['case'].split(),expected=case['status'])
            observed = {f.name:f.read_bytes().hex() for f in out.iterdir()}
            require((p.stdout,p.stderr,observed) ==
                    (case['stdout'].encode(),case['stderr'].encode(),case['files']),
                    (name,case['case'],p.stdout[:300],p.stderr[:300],observed.keys()))
            runs += 1
    require(runs == 61, 'incomplete example runs')
    return results,runs


def validate(vm, work, native):
    ref = json.loads(REFERENCE.read_text(encoding='utf-8'))
    require(digest(SEED) == ref['driver'], 'unexpected seed')
    require(run(vm,'verify',SEED).stdout == b'OK SLB4\n', 'seed verification')
    damaged = work/'sérült.slb'
    raw = bytearray(SEED.read_bytes())
    raw[-1] ^= 1
    damaged.write_bytes(raw)
    require(b'SL-B001' in run(vm,'verify',damaged,expected=3).stderr, 'bad digest accepted')
    env = dict(os.environ, SUNLESS_VM=str(vm))
    host = run(sys.executable,ROOT/'tests/m7_host.py','-v',env=env)
    require(b'Ran 6 tests' in host.stderr and b'OK' in host.stderr, host.stderr)
    print(host.stderr.decode(errors='replace'), flush=True)
    if native:
        from m7_console import check_console
        check_console(vm,work)
    hashes = [digest(SEED)]
    previous = SEED
    for stage in (2,3):
        current = work/f'driver{stage}.slb'
        build(vm,previous,ROOT/'compiler_sun/Driver.sun',current)
        hashes.append(digest(current))
        require(current.read_bytes() == previous.read_bytes() and hashes[-1] == hashes[0], current)
        print(current.name, hashes[-1], flush=True)
        previous = current
    modules,runs = corpus(vm,previous,ref,work)
    return dict(mode='windows-x64' if native else 'linux-control', system=platform.platform(),
                vm_sha256=digest(vm), driver_sha256=hashes, host_tests=6, bad_digest_rejected=True,
                console_screen='passed' if native else 'not run', reference_sha256=digest(REFERENCE),
                modules=modules, runs=runs)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--linux-control',action='store_true')
    parser.add_argument('--report',type=Path,required=True,help='new JSON output, never overwritten')
    args = parser.parse_args()
    native = not args.linux_control
    if native and sys.platform != 'win32':
        parser.error('native Windows Python required, use --linux-control only for the Linux comparison')
    if not native and sys.platform != 'linux':
        parser.error('--linux-control requires Linux')
    if args.report.exists():
        parser.error('choose a new report path')
    vm = ROOT/('sunless-vm.exe' if native else 'sunless-vm')
    if native:
        check_pe(vm)
    with tempfile.TemporaryDirectory(prefix='Sunless M7 ') as tmp:
        report = validate(vm,Path(tmp).resolve(),native)
    with args.report.open('x',encoding='utf-8',newline='\n') as f:
        json.dump(report,f,indent=2)
        f.write('\n')
    print(report['mode'], len(report['modules']), 'modules,', report['runs'], 'runs OK')


if __name__ == '__main__':
    main()
