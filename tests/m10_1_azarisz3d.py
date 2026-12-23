"""Run with py -3 tests/m10_1_azarisz3d.py after mingw32-make windows."""
import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
GAME = Path('examples/engine3d/Azarisz3D.sun')
CLI = ROOT / 'sunless.exe'


def call(*args):
    result = subprocess.run([CLI, *args], cwd=ROOT, capture_output=True, timeout=100)
    if result.returncode:
        logs = sorted((ROOT / 'error').glob('log_*.log'))
        if logs:
            report = json.loads(logs[-1].read_text(encoding='utf-8').splitlines()[-1])
            print({k: report.get(k) for k in ('code', 'hint', 'message', 'source', 'line', 'column')})
        raise RuntimeError(result.stderr.decode('utf-8', 'replace'))
    return result.stdout.strip()


def main():
    call('check', GAME)
    print('Azarisz3D check OK')
    (ROOT / '.tmp').mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / '.tmp') as tmp:
        out = Path(tmp).relative_to(ROOT) / 'desert.slb'
        call('build', GAME, '-o', out)
        call('verify', out)
        steps = ('--steps', '500000000')
        code = call(*steps, 'exec', out, 'Smoke')
        if code != b'0':
            raise AssertionError(f'Azarisz3D geometry or combat rule {code!r}')
        print('Azarisz3D four layers, tower fade, jump, skills and boss phases OK')
        for role in ('Blader', 'Crosser', 'Trapper'):
            code = call(*steps, '--allow', 'console.write', 'exec', out, role)
            if code != b'0':
                raise AssertionError((role, code))
            print(f'Azarisz3D {role} live OK')
            if role == 'Crosser':
                print('Azarisz3D lock, all three Crypt King phases and victory OK')
        subprocess.run(['pwsh', '-NoProfile', '-File', 'tests/terrain_capture.ps1',
                        out, '-Desert'], cwd=ROOT, timeout=60, check=True)


if __name__ == '__main__':
    main()
