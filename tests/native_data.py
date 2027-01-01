"""Host/SaveFS interoperability with private temporary disks only."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from interchange import transform
from native_boot import SLOT
from native_data import exclusive,import_file,export_file,list_files,mount,check_exchange


class Exchange(unittest.TestCase):
    def setUp(self):
        td=tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        self.root=Path(td.name)
        self.disk=self.root/'profile'/'desktop.raw'
        self.path=self.root/'note.txt'
        self.path.write_bytes('Árvíztűrő tükörfúrógép\n'.encode('utf-16'))

    def test_unicode(self):
        self.assertEqual(import_file(self.disk,self.path),'NOTE.TXT')
        out=self.root/'out.txt'
        export_file(self.disk,'NOTE.TXT',out)
        self.assertEqual(out.read_bytes(),self.path.read_bytes().decode('utf-16').encode())
        with self.assertRaises(ValueError):
            export_file(self.disk,'NOTE.TXT',out)
        with self.assertRaises(ValueError):
            import_file(self.disk,self.path)

    def test_lock(self):
        with exclusive(self.disk,True):
            with self.assertRaises(ValueError):
                import_file(self.disk,self.path)
        self.assertEqual(list_files(self.disk),[])

    def test_invalid(self):
        for name,raw in [('bad.csv',b'a,b\n3'),('bad.json',b'{"x":0,"x":1}'),
                         ('bad.txt',b'\x00'),('bad.png',b'PNG'),('bad.wav',b'RIFF'),
                         ('bad.slb',b'SLB4'),('x'*32+'.txt',b'a')]:
            path=self.root/name
            path.write_bytes(raw)
            with self.assertRaises(ValueError):
                import_file(self.disk,path)
        self.assertFalse(self.disk.exists())

    def test_quota_and_scope(self):
        for n in range(8):
            path=self.root/f'{n}.txt'
            path.write_bytes(b'AB')
            import_file(self.disk,path)
        with self.assertRaises(ValueError):
            import_file(self.disk,self.path)
        with self.disk.open('rb') as f:
            self.assertEqual(mount(f)[0],9)
            f.seek(512*(1+2*SLOT))
            self.assertEqual(f.read(16),bytes.fromhex('53534631010000000100000000000000'))

    def test_interruption(self):
        import_file(self.disk,self.path)
        path=self.root/'next.json'
        path.write_bytes(b'{"x":1}')
        with patch('native_data.os.fsync',side_effect=OSError('power lost')):
            with self.assertRaises(OSError):
                import_file(self.disk,path)
        self.assertEqual([name for name,_ in list_files(self.disk)],['NOTE.TXT'])
        import_file(self.disk,path)
        with self.disk.open('r+b') as f:
            f.seek(2*512)
            f.write(b'X')
        self.assertEqual([name for name,_ in list_files(self.disk)],['NOTE.TXT'])
        with self.disk.open('r+b') as f:
            f.seek((2+SLOT)*512)
            f.write(b'X')
        with self.assertRaises(ValueError):
            import_file(self.disk,path)

    def test_roundtrip(self):
        self.path.write_bytes(b'SUNLESS 18.4')
        import_file(self.disk,self.path)
        check_exchange(self.disk,self.root)
        export_file(self.disk,'PEAKS.SLAS',self.root/'raw.slas')
        self.assertEqual(transform((self.root/'raw.slas').read_bytes(),'.slas','.png'),
                         (self.root/'peaks.png').read_bytes())
        import struct
        pcm=bytes(24)
        raw=struct.pack('<4sI4s4sIHHIIHH4sI',b'RIFF',36+len(pcm),b'WAVE',b'fmt ',
                        16,1,1,8000,16000,2,16,b'data',len(pcm))+pcm
        src=self.root/'sample.aiff'
        src.write_bytes(transform(raw,'.wav','.aiff'))
        key=import_file(self.disk,src)
        out=self.root/'out.wav'
        export_file(self.disk,key,out)
        self.assertEqual(out.read_bytes(),raw)


if __name__=='__main__':
    unittest.main()
