"""Exercise virtual models without a display or filesystem grant."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / ('sunless.exe' if os.name == 'nt' else 'sunless')
BOX = 'SLM1 box -1 -1 -1 1 1 1 255'
SOURCE = """module Probe
use std.console.resources as R
pub proc Main in [] read [] edit [] fx [console.write] out I32
  do
    let file:Text := "NAME"
    let model:Text := "DATA"
    run ok:Bool := (R.DefineModel [] [file model] [])
    run a:I32 := (R.OpenModel [] [file] [])
    when (not ok) do return a end
    run again:Bool := (R.DefineModel [] [file model] [])
    when again do return 2 end
    run b:I32 := (R.OpenModel [] [file] [])
    when (not (eq a b)) do return 3 end
    run one:Bool := (R.Release [a] [] [])
    run two:Bool := (R.Release [b] [] [])
    run stale:Bool := (R.Release [a] [] [])
    when stale do return 4 end
    run c:I32 := (R.OpenModel [] [file] [])
    when (eq c 0) do return 5 end
    when (eq c a) do return 6 end
    run used:I32 := (R.UsedBytes [] [] [])
  give used
end
"""


class VirtualModels(unittest.TestCase):
    def probe(self, expect, name='test.slm', data=BOX, budget='16777216'):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder/'Probe.sun').write_text(SOURCE.replace('NAME', name).replace('DATA', data))
            subprocess.run([CLI, 'build', 'Probe.sun', *(['-o'] if os.name == 'nt' else []), 'Probe.slb'], cwd=tmp, check=True, timeout=30)
            p = subprocess.run([CLI, '--allow', 'console.write', 'exec', 'Probe.slb', 'Main'],
                               cwd=tmp, env=dict(os.environ, SUNLESS_RESOURCE_BYTES=budget),
                               capture_output=True, timeout=30)
            self.assertEqual(p.returncode, 0, p.stderr)
            self.assertEqual(p.stdout.strip(), str(expect).encode())
            self.assertFalse(list(folder.rglob('*.slm')))

    def test_lifetime(self):
        self.probe(480)
        self.probe(520, data=BOX + '; tri 0 0 0 1 0 0 0 1 0 255')

    def test_reject(self):
        for name in ('../bad.slm', 'test.obj', '.slm'):
            self.probe(0, name)
        for data in ('SLM2', BOX + '; tri 0', BOX + '00000000'):
            self.probe(0, data=data)
        self.probe(0, budget='479')


if __name__ == '__main__':
    unittest.main()
