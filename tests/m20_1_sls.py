"""SLS1 binary conformance, quotas and cross-platform golden image."""
from pathlib import Path
import hashlib
import json
import subprocess
import tempfile
import unittest
from m19_1_cpu import ROOT, CLI, VM


class SLS(unittest.TestCase):
    def invoke(self, data, check=False, bad=False, exe=CLI):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'test.sls'
            path.write_bytes(data)
            p = subprocess.run([exe, 'sls-check' if check else 'sls-rgba', path],
                               capture_output=True, timeout=15)
        if bad:
            self.assertEqual(p.returncode, 1)
            self.assertIn(b'SLS1 byte', p.stderr)
            self.assertEqual(p.stdout, b'')
        else:
            self.assertEqual(p.returncode, 0, p.stderr)
            return json.loads(p.stdout) if check else p.stdout

    def test_blending(self):
        data = b'\xef\xbb\xbfSLS1\t2 1\r\nclear #ff000080;pixel 0 0 #0000FF80;pixel 1 0 #ffffff00'
        self.assertEqual(self.invoke(data), bytes.fromhex('5500aac0 ff000080'))
        self.assertEqual(self.invoke(data+b';clear #00000000'), bytes(8))
        self.assertEqual(self.invoke(b'SLS1 1 1;pixel 0 0 #0a0d1aff'), b'\n\r\x1a\xff')

    def test_geometry(self):
        for command, mask in [
            ('circle 1 1 1', '010111010'), ('circle 0 0 0', '100000000'),
            ('rect 1 1 2 2', '000011011'), ('line 2 0 0 2', '001010100'),
            ('line 1 2 1 0', '010010010'), ('line 2 2 2 2', '000000001')]:
            img = self.invoke(f'SLS1 3 3;{command} #ffffffff'.encode())
            self.assertEqual(img, b''.join(bytes([255*int(x)])*4 for x in mask))

    def test_invalid(self):
        for data in [b'', b'SLS2 1 1', b'SLS1 0 1', b'SLS1 1 1025', b'SLS1 1 1 1',
                     b'SLS1 1 1\0', b'SLS1 '+b'9'*300+b' 1']:
            self.invoke(data, bad=True)
        for op in ['rect 1 1 2 2', 'line 0 0 0 2', 'circle 1 1 1', 'rect 0 0 0 1',
                   'pixel -1 0', 'other', 'pixel 1', 'pixel 0 1 2', 'clear #ff']:
            self.invoke(f'SLS1 2 2;clear #ffffffff;{op} #ffffff00'.encode(), bad=True)
        for color in [b'#1234567', b'#1234567g', b'#123456789', b'#12345678 extra']:
            self.invoke(b'SLS1 1 1;clear '+color, bad=True)

    def test_limits(self):
        data = b'SLS1 1 1'.ljust(65536)
        self.assertEqual(self.invoke(data), bytes(4))
        self.invoke(data+b' ', bad=True)
        data = b'SLS1 1 1'+b';clear #12345678'*2048
        self.assertEqual(self.invoke(data, check=True)['commands'], 2048)
        self.invoke(data+b';clear #12345678', bad=True)
        data = b'SLS1 1024 1024'+b';clear #ffffffff'*16
        meta = self.invoke(data, check=True)
        self.assertEqual((meta['bytes'], meta['work']), (4194304, 16777216))
        self.invoke(data+b';pixel 0 0 #ffffffff', bad=True)

    def test_golden(self):
        data = (ROOT/'examples/lantern.sls').read_bytes()
        for exe in (CLI, VM):
            self.assertEqual(self.invoke(data, check=True, exe=exe),
                             dict(width=64, height=64, bytes=16384, format='RGBA8',
                                  commands=27, work=11285))
            for _ in range(2):
                self.assertEqual(hashlib.sha256(self.invoke(data, exe=exe)).hexdigest(),
                                 '97c480931251ccaa2799fd726daaac7284775fe9467be4dc25722f4cb3f88c1b')


if __name__ == '__main__':
    unittest.main()
