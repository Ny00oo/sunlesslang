"""Golden SLS1 pixel-art samples and invalid pattern boundaries."""
import hashlib
import subprocess as sp
import tempfile
import unittest
from pathlib import Path
from m19_1_cpu import ROOT, CLI, VM

PAL = 'pal A #ff0000ff;pal B #00ff00ff;pal C #0000ffff;pal D #ffffffff;'
RGBA = dict(A='ff0000ff', B='00ff00ff', C='0000ffff', D='ffffffff')
PAT = PAL + 'template tile ABC/D.A;'


class Art(unittest.TestCase):
    def decode(self, src, bad=False, exe=CLI):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)/'art.sls'
            p.write_bytes(src.encode())
            r = sp.run([exe, 'sls-rgba', p], capture_output=True, timeout=15)
            if bad:
                self.assertEqual((r.returncode, r.stdout), (1, b''))
                self.assertIn(b'SLS1 byte', r.stderr)
            else:
                self.assertEqual(r.returncode, 0, r.stderr)
                return r.stdout

    def pixels(self, src, rows):
        expected = bytes.fromhex(''.join(RGBA.get(k, '00000000') for k in ''.join(rows)))
        self.assertEqual(self.decode(f'SLS1 {len(rows[0])} {len(rows)};'+src), expected)

    def test_rows(self):
        self.pixels(PAL+'row 1 0 AB.C;pixel 0 0 D;rect 1 1 3 1 B', ['DAB.C', '.BBB.'])

    def test_order(self):
        self.pixels(PAL+'layer 255;row 0 0 A.B;layer 0;clear D;layer 1;row 0 0 CCC;'
                    'layer 255;pixel 0 0 D', ['DCB'])
        self.assertEqual(self.decode('SLS1 1 1;'+PAL+'clear C;layer 4 128;row 0 0 A;'
                                     'layer 5 0;pixel 0 0 B'), bytes.fromhex('80007fff'))

    def test_rotation_and_mirror(self):
        for args, rows in [('', ['ABC','D.A']), ('2 3 90 0', ['DA','.B','AC']),
                           ('3 2 180 0', ['A.D','CBA']), ('2 3 270 0', ['CA','B.','AD']),
                           ('3 2 0 1', ['CBA','A.D']), ('3 2 0 2', ['D.A','ABC']),
                           ('3 2 0 3', ['A.D','CBA'])]:
            self.pixels(PAT+'stamp tile 0 0 '+args, rows)

    def test_crop_scale(self):
        self.pixels(PAT+'stamp tile 0 0 5 3 0 0 1 0 2 2', ['BBBCC','BBBCC','...AA'])
        self.pixels(PAT+'stamp tile 0 0 2 1', ['AB'])
        self.pixels(PAT+'stamp tile 0 0 2 2 90 1 1 0 2 2', ['AC','.B'])

    def test_reject(self):
        for cmd in ['pal A #12345678', 'pal . #ffffffff', 'row 1 0 AX', 'row 0 0 A/B',
                    'row 3 0 AA','row 0 0A','row 0 0 é','template a AA/B','template b A/',
                    'template c /A','template tile A','template x Z','stamp missing 0 0',
                    'stamp tile 0 0 1','stamp tile 0 0 2 2 90 4','stamp tile 0 0 4 4 45 0',
                    'stamp tile 0 0 1 1 0 0 2 0 2 1','stamp tile 0 0 0 2',
                    'layer 256','layer 0 256','layer 1;clear B','layer 1 0;stamp tile 3 3']:
            with self.subTest(cmd=cmd):
                self.decode('SLS1 4 4;'+PAT+cmd, True)

    def test_limits(self):
        src = 'SLS1 1 1;'+PAL+''.join(f'template t{i} A;' for i in range(64))
        self.assertEqual(self.decode(src+'stamp t63 0 0'), bytes.fromhex(RGBA['A']))
        self.decode(src+'template extra A', True)
        self.decode('SLS1 1024 1024;'+PAT+'stamp tile 0 0 1024 1024;'*17, True)
        self.pixels(PAL+'row 0 0 A'.rjust(65536-len(PAL)-9), ['A'])

    def test_fox(self):
        src = (ROOT/'examples/Fox.sls').read_text()
        self.assertIn(';'.join(src.splitlines()), (ROOT/'examples/PixelFox.sun').read_text())
        for exe in (CLI, VM):
            self.assertEqual(hashlib.sha256(self.decode(src, exe=exe)).hexdigest(),
                             '1b5b7f705c982ea5fb8a7110124f46274071f38e2992a21962dd09346fefc9c9')


if __name__ == '__main__':
    unittest.main()
