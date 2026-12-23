"""Run with py -3 tests/m10_0_terrain3d.py after mingw32-make windows."""
import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
GAME = Path('examples/engine3d/SanctumTerrain.sun')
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
    subprocess.run([ROOT / 'win-engine.exe', '--terrain'], cwd=ROOT, check=True, timeout=30)
    call('check', GAME)
    print('SanctumTerrain check OK')
    (ROOT / '.tmp').mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / '.tmp') as tmp:
        out = Path(tmp).relative_to(ROOT) / 'terrain.slb'
        call('build', GAME, '-o', out)
        call('verify', out)
        for entry, opts in [('Smoke', []), ('Timed', ['--allow', 'console.write'])]:
            code = call('--steps', '500000000', *opts, 'exec', out, entry)
            if code != b'0':
                raise AssertionError((entry, code))
        print('Sanctum interpolation, bridge, jump, TPS and flight OK')
        subprocess.run(['pwsh', '-NoProfile', '-File', 'tests/terrain_capture.ps1', out],
                       cwd=ROOT, timeout=60, check=True)


if __name__ == '__main__':
    main()
