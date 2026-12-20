"""Portable host contract. Only the standalone VM and the SLB4 seed are needed."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
VM = Path(os.environ.get('SUNLESS_VM', ROOT / ('sunless-vm.exe' if os.name == 'nt' else 'sunless-vm'))).resolve()
PROBE = r'''module Host
use std.console as Console
use std.fs as Fs
use std.file as F

pub proc Echo in [s:Text] read [] edit [] fx [console.write] out I32
  do
    run r:Result<Unit,IoError> := (Console.Write [(take s)] [] [])
  give (match r [Ok [done] 0] [Err [reason] 1])
end

pub proc Range in [path:Text start:U64 n:U64] read [] edit [] fx [fs.read] out Result<Bytes,IoError>
  do
    run b:Result<Bytes,IoError> := (Fs.ReadRange [(take path) start n] [] [])
  give (take b)
end

pub proc At in [path:Text start:U64 n:U64] read [] edit [] fx [fs.read] out Result<Bytes,IoError>
  do
    try file:FileReader := (F.Open [(take path)] [] [])
    try total:U64 := (F.Size [] [file] [])
    try tail:Bytes := (F.ReadAt [total 0] [file] [])
    run b:Result<Bytes,IoError> := (F.ReadAt [start n] [file] [])
  give (take b)
end

pub proc Copy in [src:Text dst:Text] read [] edit [] fx [fs.read fs.write] out Result<Unit,IoError>
  do
    try b:Bytes := (Fs.ReadAll [(take src) 8388608] [] [])
    run r:Result<Unit,IoError> := (Fs.WriteAll [(take dst) (take b)] [] [])
  give (take r)
end
'''


class Host(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name).resolve()
        src = cls.root / 'Host.sun'
        src.write_bytes(PROBE.encode())
        cls.module = cls.root / 'árvíz 🌙.slb'
        subprocess.run([sys.executable, ROOT/'tools/sunlessc.py', '--vm', VM, src, cls.module],
                       check=True, timeout=120)

    def setUp(self):
        temp = tempfile.TemporaryDirectory(dir=self.root)
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name)
        self.src, self.dst = self.base/'olvasás', self.base/'írás'
        for folder in (self.src, self.dst):
            (folder/'köz').mkdir(parents=True)
        self.name = 'köz/éj 🌙.bin'
        self.payload = b'\x00\xff\r\n\x1a!\x80'
        (self.src/self.name).write_bytes(self.payload)

    def call(self, flags, *args, status=0):
        p = subprocess.run([VM, *flags, 'exec', self.module, *map(str,args)],
                           capture_output=True, timeout=20)
        self.assertEqual(p.returncode, status, (args, p.stderr[:500]))
        self.assertNotIn(b'Sanitizer', p.stderr)
        self.assertNotIn(b'runtime error:', p.stderr)
        return p.stdout

    def io(self, *args):
        return json.loads(self.call(['--allow-read',self.src,'--allow-write',self.dst], *args))

    def test_utf8_pipe(self):
        text = 'Árvíztűrő tükörfúrógép 🌙\n'
        self.assertEqual(self.call(['--allow','console.write'], 'Echo', text), text.encode()+b'0\n')

    def test_new_binary_only(self):
        self.assertEqual(self.io('Copy',self.name,self.name)['tag'], 'Ok')
        (self.src/self.name).write_bytes(b'changed')
        self.assertEqual(self.io('Copy',self.name,self.name)['tag'], 'Err')
        self.assertEqual((self.dst/self.name).read_bytes(), self.payload)
        self.assertEqual(list((self.dst/'köz').iterdir()), [self.dst/self.name])

    def test_offsets(self):
        for op in ('At','Range'):
            self.assertEqual(self.io(op,self.name,1,4), {'tag':'Ok','values':[{'hex':'ff0d0a1a'}]})
            self.assertEqual(self.io(op,self.name,7,0)['tag'], 'Ok')
            for offset,count in [(7,1),(8,0),(2**64-1,2),(0,8388609)]:
                self.assertEqual(self.io(op,self.name,offset,count)['tag'], 'Err')

    def test_portable_paths(self):
        names = ['', '.', '..', '../out', '/root', 'a//b', './a', 'köz/../x', 'köz/',
                 'C:x', 'C:/x', r'C:\x', r'\\server\share', '//server/share', r'a\b', 'x:stream','a\tb']
        if os.name == 'nt':
            names += ['NUL.txt','com1','a.','x ','LPT².log','.. /escape']
        for name in names:
            with self.subTest(path=name):
                # Linux accepts these literal names. A missing file must not mask a bug.
                if os.name != 'nt' and name and '/' not in name and name not in ('.','..'):
                    (self.src/name).write_bytes(b'abc')
                for op in ('Range','At'):
                    self.assertEqual(self.io(op,name,0,0)['tag'], 'Err')
                self.assertEqual(self.io('Copy',name,'bad')['tag'], 'Err')
                self.assertEqual(self.io('Copy',self.name,name)['tag'], 'Err')
        self.assertEqual(list(self.dst.iterdir()), [self.dst/'köz'])

    def test_denied(self):
        self.assertEqual(self.call([], 'Echo', 'x', status=5), b'')
        self.assertEqual(self.call([], 'At', self.name,0,1,status=5), b'')
        self.assertEqual(self.call(['--allow-read',self.src], 'Copy',self.name,'x',status=5), b'')

    def test_directory_link(self):
        outside = self.base/'outside'
        outside.mkdir()
        (outside/'secret').write_bytes(b'private')
        for folder in (self.src,self.dst):
            link = folder/'jump'
            if os.name == 'nt':
                subprocess.run(['cmd.exe','/d','/c','mklink','/J',link,outside],check=True)
            else:
                link.symlink_to(outside, target_is_directory=True)
        self.assertEqual(self.io('At','jump/secret',0,1)['tag'], 'Err')
        self.assertEqual(self.io('Copy',self.name,'jump/written')['tag'], 'Err')
        self.assertFalse((outside/'written').exists())


if __name__ == '__main__':
    unittest.main()
