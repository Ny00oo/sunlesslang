"""Run against the complete offline Desktop artifact, without QEMU."""
import io
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from desktop_rc import bundle, verify, IMAGES, NAME, accept
from native_desktop import test_module


class Candidate(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name)
        cls.pkg = cls.root/(NAME+'.pyz')
        cls.images = [cls.root/k for k in IMAGES]
        for i,path in enumerate(cls.images):
            path.write_bytes(bytes([i])*8388608)
        bundle(*cls.images,test_module(),cls.pkg)

    def invoke(self,*args):
        return subprocess.run([sys.executable,str(self.pkg),*args],cwd=self.root,
            env=dict(os.environ,HOME=str(self.root),USERPROFILE=str(self.root)),
            capture_output=True,timeout=20)

    def test_repeatable(self):
        other = self.root/'second.pyz'
        bundle(*self.images,test_module(),other)
        self.assertEqual(self.pkg.read_bytes(),other.read_bytes())
        self.assertEqual(self.invoke('--verify').returncode,0)

    def test_damage(self):
        with zipfile.ZipFile(self.pkg) as z:
            files = {k:z.read(k) for k in z.namelist()}
        for name,value in [('desktop.img',bytes([2])*8388608),('Native.slb',None),
                           ('extra',b''),('manifest.json',b'{}')]:
            data = io.BytesIO()
            with zipfile.ZipFile(data,'w') as z:
                for k,v in dict(files,**{name:value}).items():
                    if v is not None:
                        z.writestr(k,v)
            with zipfile.ZipFile(data) as z,self.assertRaises(ValueError):
                verify(z)

    def test_options(self):
        for args in [('--check-rc','--list'),('--small','--check'),('--build',),
                     ('--verify','--app','x.slb'),('--image=x',)]:
            self.assertEqual(self.invoke(*args).returncode,2)
        self.assertFalse((self.root/'.sunless').exists())

    def test_incomplete(self):
        with self.assertRaises(ValueError):
            accept([])

    def test_offline(self):
        with tempfile.TemporaryDirectory() as td:
            env=dict(os.environ,HOME=td,USERPROFILE=td)
            path=Path(td)/'notes.txt'
            path.write_bytes(b'RC TEST')
            for args in [('--import','notes.txt'),('--export','NOTES.TXT','copy.txt')]:
                subprocess.run([sys.executable,str(self.pkg),*args],cwd=td,env=env,
                               check=True,timeout=20)
            self.assertEqual((Path(td)/'copy.txt').read_bytes(),path.read_bytes())


if __name__=='__main__':
    unittest.main()
