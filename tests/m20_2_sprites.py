"""Compile isolated single-file sprite guests, then run them without file grants."""
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM, WIN

HEADER = """module Probe
use std.console.resources as R
pub proc Main in [] read [] edit [] fx [console.write] out I32
  do
    let name:Text := "sun.sls"
    let source:Text := "SLS1 1 1;pixel 0 0 #0f1e5aff"
"""
DEFINE = "    run defined:Bool := (R.DefineSprite [] [name source] [])\n"


class Sprites(unittest.TestCase):
    def probe(self, source, budget=4, expect=0, flags=()):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder/'Probe.sun').write_bytes(source.encode())
            sp.run([CLI, 'build', 'Probe.sun', *(['-o'] if WIN else []), 'Probe.slb'],
                   cwd=tmp, timeout=30, check=True)
            (folder/'Probe.sun').unlink()
            p = sp.run([VM, *flags, '--allow', 'console.write', 'exec', 'Probe.slb', 'Main'],
                       cwd=tmp, capture_output=True, timeout=30,
                       env=dict(os.environ, SUNLESS_RESOURCE_BYTES=str(budget), SUNLESS_AUDIT='1'))
            self.assertEqual((p.returncode, p.stdout.strip()), (0, str(expect).encode()), p.stderr)
            self.assertIn(b'live_bytes=0', p.stderr)
            self.assertEqual(list(folder.glob('*.sls')), [])

    def test_lifetime(self):
        self.probe(HEADER + DEFINE + """
    run dup:Bool := (R.DefineSprite [] [name source] [])
    when (or dup (not defined)) do return 1 end
    let alias:Text := "second.sls"
    let equivalent:Text := "SLS1 1 1;clear #0F1E5AFF"
    run same:Bool := (R.DefineSprite [] [alias equivalent] [])
    run a:I32 := (R.OpenSprite [] [name] [])
    run b:I32 := (R.OpenSprite [] [alias] [])
    when (or (not same) (or (eq a 0) (ne a b))) do return 2 end
    run one:Bool := (R.Release [a] [] [])
    run two:Bool := (R.Release [b] [] [])
    run trimmed:I32 := (R.TrimCache [] [] [])
    run c:I32 := (R.OpenSprite [] [name] [])
    run stale:Bool := (R.Release [a] [] [])
    when (or stale (or (eq a c) (eq c 0))) do return 3 end
    run used:I32 := (R.UsedBytes [] [] [])
  give (if (and one two) used 8)
end
""", expect=4)

    def test_rejection(self):
        for name, data, cap in [('../sun.sls', 'SLS1 1 1', 4), ('sun.slm', 'SLS1 1 1', 4),
                                ('sun.sls', 'SLS1 1 1;bad', 4), ('sun.sls', 'SLS1 1 1', 3),
                                ('sun.sls', 'SLS1 1024 1024', 4194304)]:
            header = HEADER.replace('sun.sls', name).replace('SLS1 1 1;pixel 0 0 #0f1e5aff', data)
            self.probe(header + DEFINE + """
    run missing:I32 := (R.OpenSprite [] [name] [])
    run used:I32 := (R.UsedBytes [] [] [])
  give (if defined 1 (add missing used))
end
""", cap, flags=('--heap-mib', '1'))

    def test_shared_texture(self):
        demo = (ROOT/'examples/AsyncResources.sun').read_text()
        prefix = demo[:demo.index('    let name:')].replace('module AsyncResources', 'module Probe')
        suffix = demo[demo.index('pub proc Main'):]
        for first, async_load in [(True, False), (False, False), (True, True), (False, True)]:
            raw = ('    run req:I32 := (R.TextureAsync [1 1] [data] [])\n' if async_load else
                   '    run raw:I32 := (R.Texture [1 1] [data] [])\n')
            body = HEADER[HEADER.index('    let name:'):] + (DEFINE+raw if first else raw+DEFINE)
            if async_load:
                body += '    run raw:I32 := (R.AwaitLoad [req] [] [])\n'
            self.probe(prefix + body + """
    run a:I32 := (R.OpenSprite [] [name] [])
    run used:I32 := (R.UsedBytes [] [] [])
    run one:Bool := (R.Release [a] [] [])
    run two:Bool := (R.Release [raw] [] [])
    when (or (ne a raw) (not defined)) do return (tag Result<I32,IoError> Ok 9) end
  give (tag Result<I32,IoError> Ok (if (and one two) used 8))
end
""" + suffix, expect=4)

    def test_embedded_demo(self):
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp)/'VirtualSprite.sun').write_bytes((ROOT/'examples/VirtualSprite.sun').read_bytes())
            sp.run([CLI, 'build', 'VirtualSprite.sun', *(['-o'] if WIN else []), 'VirtualSprite.slb'],
                   cwd=tmp, timeout=60, check=True)
            if os.environ.get('SUNLESS_DEMO_CLI'):
                player = Path(os.environ['SUNLESS_DEMO_CLI']).resolve()
                p = sp.run([player, '--allow', 'console.write', 'exec', 'VirtualSprite.slb', 'Main'],
                           cwd=tmp, timeout=120, capture_output=True,
                           env=dict(os.environ, SUNLESS_AUDIT='1'))
                self.assertEqual((p.returncode, p.stdout.strip()), (0, b'0'), p.stderr)
                self.assertIn(b'live_bytes=0', p.stderr)


if __name__ == '__main__':
    unittest.main()
