"""Stage the tested runtime, then compile and run hello using only staged files."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = ROOT / 'docs/agent/m6-emit-0.7.0.json'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def stage(folder, vm, report, native):
    results = json.loads(report.read_bytes())
    ref = json.loads(REFERENCE.read_bytes())
    modules = {row['source']:row['reference'] for row in ref['cases']}
    expected = dict(mode='windows-x64' if native else 'linux-control',
                    vm_sha256=sha(vm), driver_sha256=[ref['driver']]*3,
                    host_tests=6, bad_digest_rejected=True, modules=modules, runs=61,
                    console_screen='passed' if native else 'not run', reference_sha256=sha(REFERENCE))
    for key,value in expected.items():
        if results.get(key) != value:
            raise ValueError(f'validation mismatch: {key}')
    files = ['SUNLESS_AI_PROMPT.md','spec/api/v1.json','spec/api/catalog.json','docs/roadmap/M15.0.md','docs/roadmap/M11.4.md','docs/roadmap/M12.2.md','docs/roadmap/Resources.sun','docs/roadmap/Batch.sun','docs/roadmap/M12.3.md','docs/roadmap/M12.4.md','docs/roadmap/M12.5.md','docs/benchmarks/m12.5-windows.json','docs/benchmarks/m12.4-windows.json','compiler_sun/driver.slb','tools/check_bundle.py','tools/stdlib.json',
             'tools/sunlessc.py','examples/hello/src/App.sun','docs/human/windows.md',
             'tests/m7_host.py','demos/gdi/Frame.sun','demos/gdi/Pulse.sun','examples/engine2d/Arena.sun',
             'examples/engine2d/SpriteDemo.sun','examples/engine2d/data/ship.slas',
             'examples/engine2d/PlatformerDemo.sun','examples/engine2d/Platform.sun','examples/engine2d/Particles.sun',
             'examples/engine2d/WorldDemo.sun','examples/engine2d/data/tileset.slas','examples/engine2d/data/world.map',
             'examples/engine2d/Sound.sun','examples/engine2d/audio/ember_vale.mid',
             'examples/engine2d/SurvivorDemo.sun','examples/engine2d/ShooterDemo.sun','examples/engine2d/save/README.md',
             'examples/engine2d/RaycasterDemo.sun','examples/engine2d/azarisz.sun','examples/engine3d/SanctumTerrain.sun',
             'examples/engine3d/Azarisz3D.sun',
             'examples/engine2d/AudioDemo.sun','examples/engine2d/audio/bell.wav',
             'examples/engine2d/audio/chime.ogg','examples/engine2d/audio/orbit.mid','AUDIO-LICENSES.txt',
             'docs/engine_2d.md','LICENSE']
    files += [file.relative_to(ROOT) for file in sorted((ROOT/'compiler_sun').glob('*.sun'))]
    files += [file.relative_to(ROOT) for file in sorted((ROOT/'sunapps').glob('*.sun'))]
    files.extend(['docs/roadmap/M13.0.md', 'docs/roadmap/M13.1.md', 'docs/roadmap/M13.2.md', 'docs/roadmap/M13.3.md', 'docs/roadmap/M13.4.md', 'docs/roadmap/M13.5.md', 'docs/roadmap/M13.6.md', 'docs/roadmap/M13.7.md', 'docs/roadmap/M14.0.md', 'docs/roadmap/M14.1.md', 'docs/roadmap/M14.2.md', 'docs/roadmap/M14.3.md', 'docs/roadmap/widget-app.json', 'tools/sunapp.py', 'tools/lifecycle.py', 'docs/roadmap/M14.4.md', 'docs/roadmap/M14.5.md', 'docs/roadmap/Exchange.sun', 'docs/roadmap/exchange.json', 'tools/interchange.py', 'docs/roadmap/InputDemo.sun'])
    files.extend('examples/engine/src/' + name + '.sun' for name in
                 ('TextField', 'Controls', 'Interface', 'Widgets', 'WidgetDemo', 'WidgetChecks', 'Voxels', 'VoxelMesh', 'VoxelSave', 'VoxelDemo', 'Frontier', 'Navigation', 'NavigationDemo',
                  'MathMage', 'MageRules', 'MageBook', 'MageArt', 'Effects', 'Sigil', 'EffectDraw', 'EffectProbe', 'SpellDemo',
                  'Animation', 'Tween', 'AnimatedScene', 'AnimationProbe', 'AnimationDemo',
                  'Collision3D', 'Terrain3D', 'Character3D', 'PhysicsDemo',
                  'Collision2D', 'SceneCollision', 'TileGrid', 'CollisionDemo',
                  'Transform', 'Scenes', 'SceneDemo', 'GameLoop', 'FixedGame', 'LoopDemo', 'FixedDemo', 'Replay', 'Scheduler',
                  'Components', 'Motion', 'World', 'Entity'))
    files.extend(['docs/roadmap/M16.7.md', 'docs/roadmap/M16.6.md', 'docs/roadmap/M16.5.md', 'tools/model_bench.py', 'benchmarks/model_tasks.json',
                  'docs/benchmarks/m15.5-qwen.json', 'docs/roadmap/M15.5.md', 'docs/roadmap/M16.0.md', 'docs/roadmap/M16.1.md',
                  'tools/math_mage.py', 'examples/engine/math-mage.json', 'docs/roadmap/M16.3.md',
                  'tools/library.py', 'tools/console_library.py', 'tools/family.py', 'docs/roadmap/M16.2.md'])
    files.extend(['tools/gamegen.py', 'tools/game/Track.sun.in', 'tools/game/collect.inc',
                  'tools/game/timing.inc', 'docs/roadmap/M15.4.md', 'docs/roadmap/lock-reply.json'])
    files.extend(['tools/pipeline.py', 'docs/roadmap/M15.3.md',
                  'examples/templates/game/tests.json', 'examples/templates/desktop/tests.json'])
    files.extend(['docs/roadmap/M15.2.md', 'examples/templates/game/Lamps.sun',
                  'examples/templates/game/app.json', 'examples/templates/desktop/Tasks.sun',
                  'examples/templates/desktop/app.json'])
    files.extend(['docs/roadmap/M15.1.md', 'docs/agent/effects.json', 'docs/agent/tasks/index.json'])
    files.extend(file.relative_to(ROOT) for file in sorted((ROOT/'docs/agent/tasks').glob('*.md')))
    for name in files:
        dest = folder/name
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(ROOT/name,dest)
    if native:
        shutil.copy2(ROOT/'sunlessconsole.exe',folder/'sunlessconsole.exe')
        shutil.copy2(ROOT/'sunlessapps.exe',folder/'sunlessapps.exe')
        shutil.copy2(ROOT/'sunless.exe',folder/'sunless.exe')
        for frame in ('Options.png','Azarisz3D.png','SanctumTerrain.png','SurvivorDemo.png','LevelUp.png','Boss1.png','Boss2.png','Boss3.png'):
            shutil.copyfile(ROOT/'.tmp'/frame,folder/frame)
        shutil.copyfile(ROOT/'.tmp/ShooterDemo.png',folder/'ShooterDemo.png')
        shutil.copyfile(ROOT/'.tmp/RaycasterDemo.png',folder/'RaycasterDemo.png')
        shutil.copyfile(ROOT/'.tmp/RaycasterADS.png',folder/'RaycasterADS.png')
        shutil.copyfile(ROOT/'.tmp/PlatformerDemo.png',folder/'PlatformerDemo.png')
        shutil.copyfile(ROOT/'.tmp/WorldDemo.png',folder/'WorldDemo.png')
        shutil.copyfile(ROOT/'.tmp/cli-x64.json',folder/'cli-x64.json')
        index = json.loads((folder/'docs/agent/tasks/index.json').read_bytes())
        embedded = subprocess.check_output([folder/'sunless.exe', '--ai-guide', 'json'],
                                           cwd=folder, timeout=30)
        if json.loads(embedded) != index:
            raise ValueError('Embedded guide index mismatch')
        for topic, task in index['tasks'].items():
            for name in [f'docs/agent/tasks/{topic}.md', *task['files']]:
                if not (folder/name).is_file():
                    raise ValueError(f'Missing guide reference: {name}')
        cli = json.loads((folder/'cli-x64.json').read_bytes())
        if (cli['cli_sha256'] != sha(folder/'sunless.exe') or cli['driver_sha256'] != ref['driver']
                or cli['modules'] != len(modules) or not cli['standalone_hello']
                or not cli['no_overwrite'] or not cli['permissions_and_steps']):
            raise ValueError('CLI validation mismatch')
    shutil.copyfile(report,folder/report.name)
    shutil.copy2(vm,folder/vm.name)
    if sha(folder/vm.name) != results['vm_sha256'] or sha(folder/'compiler_sun/driver.slb') != ref['driver']:
        raise ValueError('staged binaries differ from tested binaries')
    with tempfile.TemporaryDirectory(dir=folder.parent) as tmp:
        target = Path(tmp)/'hello.slb'
        env = dict(os.environ, PYTHONDONTWRITEBYTECODE='1')
        subprocess.run([sys.executable,'tools/sunlessc.py','examples/hello/src/App.sun',target],
                       cwd=folder,env=env,check=True,timeout=120)
        output = subprocess.check_output([folder/vm.name,'--allow','console.write','exec',target,'Main'],
                                         cwd=folder,timeout=30)
        if sha(target) != modules['hello/src/App'] or output != b'Sunless Engine\n0\n':
            raise ValueError('staged hello mismatch')
        if native:
            hello = subprocess.check_output([folder/'sunless.exe','--allow','console.write','run',
                                             'examples/hello/src/App.sun'],cwd=folder,timeout=120)
            if hello != output.splitlines(keepends=True)[0]:
                raise ValueError('standalone CLI package mismatch')
    if native:
        subprocess.run([sys.executable, '-B', 'tools/hardware.py', '--prepare',
                        str((folder / 'hardware').resolve())], cwd=ROOT, check=True, timeout=300)
        # Ship an installable offline game. Never install it or grant rights here.
        sample = folder/'packages/Lamps.sunapp'
        sample.parent.mkdir()
        subprocess.run([sys.executable, '-B', 'tools/sunapp.py', 'pack',
                        'examples/templates/game/app.json', 'packages/Lamps.sunapp',
                        '--source', 'examples/templates/game/Lamps.sun'],
                       cwd=folder, check=True, timeout=120)
        subprocess.run([sys.executable, '-B', 'tools/sunapp.py', 'verify', 'packages/Lamps.sunapp'],
                       cwd=folder, check=True, timeout=60)
        subprocess.run([sys.executable, '-B', 'tools/sunapp.py', 'pack',
                        'examples/engine/math-mage.json', 'packages/MathMage.sunapp',
                        '--source', 'examples/engine/src/MathMage.sun'],
                       cwd=folder, check=True, timeout=240)
        subprocess.run([sys.executable, '-B', 'tools/sunapp.py', 'verify', 'packages/MathMage.sunapp'],
                       cwd=folder, check=True, timeout=60)
    rows = [f'{sha(p)}  {p.relative_to(folder).as_posix()}\n'
            for p in sorted(folder.rglob('*')) if p.is_file()]
    (folder/'SHA256SUMS.txt').write_bytes(''.join(rows).encode())


def main():
    if sys.platform != 'win32':
        raise SystemExit('Windows packaging requires native Windows Python')
    dest = ROOT/'dist/Sunless-Windows-x64'
    dest.parent.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        folder = Path(tmp)/'runtime'
        folder.mkdir()
        stage(folder,ROOT/'sunless-vm.exe',ROOT/'windows-x64.json',True)
        folder.rename(dest)


if __name__ == '__main__':
    main()
