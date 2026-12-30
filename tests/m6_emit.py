"""M6.4a. Build only the seed with C. The guest sees source and an empty output directory."""
import hashlib
import json
import os
import random
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from m6_lexer import ROOT, TMP, LIMIT, VM, digest
sys.path.insert(0, str(ROOT / 'tools'))
from check_bundle import pack

SAN = VM.name.endswith('-san')
SEED = 6402026
# No concrete function in these files. Each is imported by a tested App.
DEPENDENCIES = {'project/Engine/Types', 'generic/src/Utility', 'records/src/Geometry',
                'variants/src/Loading', 'resource/src/Loading'}
# Record parameters are unavailable on the VM CLI. Verify the standalone
# binaries too, then exercise these operations through the respective App.
INDIRECT = {'project/Game', 'project/Engine/Physics', 'engine/src/World', 'engine/src/Replay'}
CASES = {
    'bootstrap/Tokens': ['ScanProbe 5 0', 'ScanProbe 3 2', 'ScanProbe 2 3'],
    'bootstrap/Output': ['SavePair result 0 255', 'CopyFile sample.bin copy', 'SavePair bad 256 0'],
    'assets/src/App': ['Main', 'RangeSize sample.bin 1 4', 'RangeSize missing 0 1'],
    'assets/src/Assets': ['Size sample.bin', 'Same sample.bin sample.bin'],
    'compare/before': ['Score 42'], 'compare/after': ['Score 42'],
    'engine/src/App': ['Main', 'Tick false 0.5 4', 'ReplayFrames 1 0.5 0 1 2 0.5', 'Reuse'],
    'engine/src/Entity': ['Empty'], 'engine/src/Components': ['Empty'],
    'engine/src/Motion': ['New 1 2 3 4'], 'engine/src/Scheduler': ['Uses 0'],
    'engine/src/Rolling': ['ValidLast 1'],
    'generic/src/App': ['Main', 'Score 5'], 'variants/src/App': ['Main', 'Width 1', 'Width 42'],
    'm2': ['Factorial 6', 'SumBelow 7', 'Swap 1 2', 'Tick false 2 3 4 5'],
    'm3': ['Distance true', 'Distance false', 'Checked true', 'Checked false',
           'Precision 2.5 4', 'Transfer kék', 'Default false'],
    'motion': ['Unchanged 2 3 0', 'Unchanged 2 3 4'],
    'project/Engine/Math': ['Advance 10 4 0.5'],
    'resource/src/App': ['Main', 'SampleBalanced grid.slas 0 0 1 2', 'Load missing'],
    'resource/src/Resource': ['Inspect sample.slas'], 'resource/src/Asset': ['Load sample.slas'],
    'resource/src/Rows': ['Balanced grid.slas 0 0 1 2'],
    'resource/src/Partial': ['Fetch grid.slas 0 0'], 'resource/src/Texture': ['SamplePath grid.slas 1 0'],
    'sourcemap/MathOps': ['Divide 84 2'], 'sourcemap/App': ['Score 2', 'Score 0'],
    'trace/Guard': ['Score 0', 'Score 3'], 'trace/Ratio': ['Score 0', 'Score 3'],
}


def run(*args, expected=0):
    p = subprocess.run([str(x) for x in args], capture_output=True, timeout=300)
    if p.returncode != expected or b'Sanitizer' in p.stderr or b'runtime error:' in p.stderr:
        raise AssertionError((args, p.returncode, p.stdout[:200], p.stderr[:800]))
    return p


class Emitter(unittest.TestCase):
    # The bootstrap suite runs this same corpus with each self-built driver.
    # VM stays the C reference. machine executes the guest compiler and output.
    driver = None
    machine = VM
    destination = None

    @classmethod
    def setUpClass(cls):
        TMP.mkdir(exist_ok=True)
        tmp = tempfile.TemporaryDirectory(dir=TMP)
        cls.addClassCleanup(tmp.cleanup)
        cls.base = Path(tmp.name)
        cls.seed = cls.base / 'driver.slb'
        cls.ref = cls.base / 'emit-ref'
        cls.rows = []
        cls.generated = []
        cls.report = cls.destination or TMP / ('m6-emit-san.json' if SAN else 'm6-emit.json')
        cls.report.unlink(missing_ok=True)
        flags = ['-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'] if SAN else ['-O2']
        sources = sorted(Path('compiler').glob('*.c')) + sorted(Path('runtime').glob('*.c'))
        run(os.environ.get('CC', 'cc'), '-std=c17', '-ffp-contract=off', '-Icompiler', '-Iruntime',
            *flags, *sources, 'tests/emit_reference.c', '-lcrypto', '-lm', '-o', cls.ref)
        if cls.driver is None:
            run(VM, 'build', 'compiler_sun/Driver.sun', cls.seed)
        else:
            cls.seed = cls.driver
        run(cls.machine, 'verify', cls.seed)

    @classmethod
    def tearDownClass(cls):
        if len(cls.generated) == 10 and cls.rows:
            cls.report.write_text(json.dumps(dict(driver=digest(cls.seed.read_bytes()),
                version=run(VM, '--version').stdout.decode().strip(), steps=LIMIT,
                imports=sorted(DEPENDENCIES), cases=cls.rows, seed=SEED, generated=cls.generated),
                indent=2, ensure_ascii=False)+'\n')

    def compile_guest(self, folder, raw, *, game=False):
        src, out = folder / 'src', folder / 'out'
        src.mkdir()
        out.mkdir()
        (src / 'input').write_bytes(raw)
        # Large game modules exceed the original M6 ceiling while sealing SLB4.
        budget = ['--compiler-budget'] if game else ['--steps', LIMIT]
        proc = run(self.machine, *budget, '--allow-read', src, '--allow-write', out,
                   'exec', self.seed, 'Compile', 'input', 'guest.slb')
        return json.loads(proc.stdout), out / 'guest.slb'

    def execute(self, module, case, work, trap):
        work.mkdir()
        args = ['--allow', 'console.write', '--allow-read', self.data, '--allow-write', work]
        # Long gameplay simulations need the same finite budget on both VMs.
        if case in ('Smoke', 'Rally'):
            args.extend(['--steps', '500000000'])
        p = run(self.machine if module.name == 'guest.slb' else VM, *args, 'exec', module, *case.split(), expected=4 if trap else 0)
        files = {f.name: f.read_bytes().hex() for f in work.iterdir()}
        return dict(case=case, status=p.returncode, stdout=p.stdout.decode(), stderr=p.stderr.decode(), files=files)

    def compare(self, name, path, cases):
        folder = self.base / name
        folder.mkdir(parents=True)
        root = Path('examples/project') if name.startswith('project/Engine/') else None
        raw = pack(path, root)
        result, guest = self.compile_guest(folder, raw, game=name.startswith(('engine2d/', 'engine3d/', 'engine/src/SceneDemo', 'engine/src/CollisionDemo', 'engine/src/PhysicsDemo', 'engine/src/Animation', 'engine/src/EffectProbe', 'engine/src/SpellDemo', 'engine/src/MathMage', 'engine/src/Widget', 'engine/src/VoxelDemo', 'engine/src/NavigationDemo')))
        self.assertEqual(result['tag'], 'Ok', (path, result))
        self.assertEqual(run(self.machine, 'verify', guest).stdout.strip(), b'OK SLB4')
        actual = guest.read_bytes()
        self.assertEqual(hashlib.sha256(actual[:-32]).digest(), actual[-32:])
        native, target = folder / 'native.slb', folder / 'slb4.slb'
        run(VM, *(['--root', root] if root else []), 'build', path, native)
        run(VM, 'verify', native)
        run(self.ref, path, root or '', target)
        run(VM, 'verify', target)
        ref = target.read_bytes()
        if ref != actual:
            offset = next((i for i, (a, b) in enumerate(zip(ref, actual)) if a != b), min(len(ref), len(actual)))
            self.fail((name, offset, ref[offset:offset+32], actual[offset:offset+32]))
        profile = native.read_bytes()[:4].decode()
        if profile == 'SLB4':
            self.assertEqual(native.read_bytes(), actual)
        runs = []
        for i, case in enumerate(cases):
            trap = case == 'Score 0' and name in ('trace/Ratio', 'sourcemap/App')
            baseline = self.execute(native, case, folder / f'c{i}', trap)
            observed = self.execute(guest, case, folder / f's{i}', trap)
            self.assertEqual(baseline, observed)
            if case.startswith('SavePair result'):
                self.assertEqual(observed['files'], {'result': '00ff'})
            if case.startswith('CopyFile'):
                self.assertEqual(observed['files'], {'copy': (self.data / 'sample.bin').read_bytes().hex()})
            if case.startswith('SavePair bad'):
                self.assertEqual(observed['files'], {})
            runs.append(observed)
        return dict(source=name, input=digest(raw), profile=profile, size=len(actual),
                    reference=digest(ref), sunless=digest(actual), runs=runs)

    def test_examples(self):
        self.data = self.base / 'data'
        self.data.mkdir()
        for project in ('assets', 'resource'):
            for f in (Path('examples') / project / 'data').iterdir():
                (self.data / f.name).write_bytes(f.read_bytes())
        paths = {str(f.relative_to('examples').with_suffix('')): f for f in Path('examples').rglob('*.sun')}
        # M13 is tested separately from the historical example inventory.
        self.compare('engine/src/FixedDemo', paths.pop('engine/src/FixedDemo'), ['Main', 'Probe 60 0 17'])
        self.compare('engine/src/LoopDemo', paths.pop('engine/src/LoopDemo'), ['Position 120'])
        self.compare('engine/src/SceneDemo', paths.pop('engine/src/SceneDemo'),
                     ['Main', 'Hierarchy', 'Capacity', 'Boundaries'])
        self.compare('engine/src/CollisionDemo', paths.pop('engine/src/CollisionDemo'),
                     ['Main', 'MapTest', 'Edges', 'Probe 1 4 5 0', 'Event 1 10'])
        self.compare('engine/src/PhysicsDemo', paths.pop('engine/src/PhysicsDemo'),
                     ['Main', 'Slide', 'Limits', 'Probe 1 1 -2 0 0 8'])
        self.compare('engine/src/AnimationProbe', paths.pop('engine/src/AnimationProbe'),
                     ['Main', 'Control', 'Sprite 2 4 2 9', 'Pose 50 0 0.875 0.125'])
        self.compare('engine/src/AnimationDemo', paths.pop('engine/src/AnimationDemo'), ['Wings'])
        self.compare('engine/src/EffectProbe', paths.pop('engine/src/EffectProbe'),
                     ['Main', 'Geometry', 'Spark 0 0 0 30', 'Timeline 59 8'])
        self.compare('engine/src/MathMage', paths.pop('engine/src/MathMage'),
                     ['Problem 0 1', 'Problem 99 3', 'Key 14 52', 'Check 7 7'])
        self.compare('engine/src/SpellDemo', paths.pop('engine/src/SpellDemo'), ['Smoke'])
        self.compare('engine/src/WidgetChecks', paths.pop('engine/src/WidgetChecks'), ['Field', 'Button', 'Rows', 'Dialog', 'Layout', 'Focus', 'Pad', 'Themes', 'Hungarian'])
        self.compare('templates/game/Lamps', paths.pop('templates/game/Lamps'), ['Move 0 0', 'Move 3 3'])
        self.compare('templates/desktop/Tasks', paths.pop('templates/desktop/Tasks'), ['Hit 48 94', 'Toggle 0 1'])
        self.compare('engine/src/WidgetDemo', paths.pop('engine/src/WidgetDemo'), [])
        self.compare('engine/src/VoxelDemo', paths.pop('engine/src/VoxelDemo'), ['Main'])
        self.compare('engine/src/NavigationDemo', paths.pop('engine/src/NavigationDemo'), ['Main', 'Replan'])
        for module in ('MageRules', 'MageBook', 'MageArt', 'TextField', 'Controls', 'Interface', 'Widgets', 'Voxels', 'VoxelMesh', 'VoxelSave', 'Frontier', 'Navigation', 'Effects', 'Sigil', 'EffectDraw', 'Animation', 'Tween', 'AnimatedScene', 'Collision3D', 'Character3D', 'Terrain3D', 'GameLoop', 'FixedGame', 'Transform', 'Scenes',
                       'Collision2D', 'SceneCollision', 'TileGrid'):
            paths.pop('engine/src/' + module)
        # Keep the frozen M6 report stable, and compare the M8 pure physics entry separately.
        self.compare('engine2d/PlatformerDemo', paths.pop('engine2d/PlatformerDemo'), ['Smoke'])
        paths.pop('engine2d/Platform')
        paths.pop('engine2d/Particles')
        paths.pop('engine2d/Sound')
        self.compare('engine2d/SpriteDemo', paths.pop('engine2d/SpriteDemo'), [])
        self.compare('engine2d/WorldDemo', paths.pop('engine2d/WorldDemo'), [])
        self.compare('engine3d/Azarisz3D', paths.pop('engine3d/Azarisz3D'), ['Smoke'])
        self.compare('engine3d/SanctumTerrain', paths.pop('engine3d/SanctumTerrain'), ['Smoke'])
        self.compare('engine2d/azarisz', paths.pop('engine2d/azarisz'), ['Smoke'])
        self.compare('engine2d/SurvivorDemo', paths.pop('engine2d/SurvivorDemo'), ['Smoke'])
        self.compare('engine2d/ShooterDemo', paths.pop('engine2d/ShooterDemo'), ['Smoke'])
        self.compare('engine2d/RaycasterDemo', paths.pop('engine2d/RaycasterDemo'), [])
        self.compare('engine2d/AudioDemo', paths.pop('engine2d/AudioDemo'), [])
        self.compare('engine2d/Arena', paths.pop('engine2d/Arena'), ['Smoke', 'Rally'])
        self.assertTrue(DEPENDENCIES <= paths.keys())
        for name in sorted(paths.keys() - DEPENDENCIES):
            with self.subTest(name=name):
                self.rows.append(self.compare(name, paths[name], [] if name in INDIRECT else CASES.get(name, ['Main'])))
        self.assertEqual(len(self.rows), len(paths) - len(DEPENDENCIES))

    def test_generated(self):
        # Batch to amortize seed loading. Every generated function is executed.
        self.data = self.base / 'generated-data'
        self.data.mkdir()
        rng = random.Random(SEED)
        path = self.base / 'Numbers.sun'
        for batch in range(10):
            src = ['module Numbers']
            calls = []
            for i in range(100):
                name = f'N{100*batch+i}'
                x = rng.choice([-(2**31), 2**31-1, 0, -1, rng.randrange(-2**31, 2**31)])
                y = rng.randrange(-2**31, 2**31)
                expr = rng.choice([str(x), f'(max {x} {y})', f'(min {x} {y})',
                                   f'(if (lt {x} {y}) {x} {y})'])
                src.append(f'op {name} in [] read [] edit [] fx [] out I32 give {expr} end')
                calls.append(name)
            path.write_text('\n'.join(src))
            result = self.compare(f'batch{batch}', path, calls)
            result['runs_sha256'] = digest(json.dumps(result.pop('runs'), sort_keys=True).encode())
            self.generated.append(result)

    def test_ownership_and_write_grant(self):
        folder = self.base / 'ownership'
        folder.mkdir()
        result, guest = self.compile_guest(folder, b'module Bad op F in [s:Text] read [] edit [] fx [] out Text give s end')
        self.assertEqual(result['tag'], 'Err')
        self.assertFalse(guest.exists())
        run(self.machine, '--allow-read', folder / 'src', 'exec', self.seed, 'Compile', 'input', 'guest.slb', expected=5)
        self.assertFalse(guest.exists())

    def test_specialization_and_literals(self):
        self.data = self.base / 'empty'
        self.data.mkdir()
        path = self.base / 'Local.sun'
        path.write_text("""module Local
pub record Box types [T] [inner:Option<T>] end
pub op Identity types [T requires [Copy]]
  in [x:T] read [] edit [] fx [] out T
  let temp:Option<T> := (tag Option<T> Some x)
  give (match temp [Some [y] y] [None [] x])
end
pub op Wrap in [b:Box<I32>] read [] edit [] fx [] out Box<I32> give b end
pub op Value in [] read [] edit [] fx [] out I32 give (Identity<I32> -2147483648) end
pub op Small in [] read [] edit [] fx [] out F32 give 0.000000000000000000000000000000000000000000001 end
pub op Round in [] read [] edit [] fx [] out F64 give 123456789.321 end
pub op Max in [] read [] edit [] fx [] out U64 give 18446744073709551615 end
""")
        self.compare('local', path, ['Value', 'Small', 'Round', 'Max'])

    def test_reject(self):
        for i, expr in enumerate(['!', '(add 1)', 'missing', 'true', '(take 42)']):
            folder = self.base / str(i)
            folder.mkdir()
            result, guest = self.compile_guest(folder, f'module Test op F in [] read [] edit [] fx [] out I32 give {expr} end'.encode())
            self.assertEqual(result['tag'], 'Err')
            self.assertFalse(guest.exists())


if __name__ == '__main__':
    unittest.main()
