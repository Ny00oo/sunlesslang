"""Exercise the dependency check on the actual native build."""
from pathlib import Path
import struct
import sys
import unittest

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'tools'))
from native_boot import audit_kernel


class NativeLink(unittest.TestCase):
    def setUp(self):
        self.elf = bytearray((root/'.tmp/native/kernel.elf').read_bytes())
        self.ph, self.sh = struct.unpack_from('<QQ', self.elf, 32)
        count = struct.unpack_from('<H', self.elf, 60)[0]
        self.symbols = next(pos for pos in range(self.sh, self.sh+count*64, 64)
                            if struct.unpack_from('<I', self.elf, pos+4)[0]==2)

    def test_static_services(self):
        audit_kernel(self.elf)
        offset, size, strings = struct.unpack_from('<QQI', self.elf, self.symbols+24)
        names = struct.unpack_from('<Q', self.elf, self.sh+strings*64+24)[0]
        defined = set()
        for pos in range(offset+24, offset+size, 24):
            name, info, _, section = struct.unpack_from('<IBBH', self.elf, pos)
            if info==0x12 and section:
                defined.add(self.elf[names+name:].split(bytes(1),1)[0].decode())
        for fn in ('memcpy','memmove','memcmp','strlen','memset','frame_start','frame_next',
                   'window_open','window_poll','save_encode','save_select','watch_poll'):
            self.assertIn(fn, defined)

    def test_interpreter(self):
        struct.pack_into('<I',self.elf,self.ph,3)
        self.assertRaises(ValueError,audit_kernel,self.elf)

    def test_dynamic_section(self):
        struct.pack_into('<I',self.elf,self.sh+64+4,6)
        self.assertRaises(ValueError,audit_kernel,self.elf)

    def test_external_symbol(self):
        offset = struct.unpack_from('<Q', self.elf, self.symbols+24)[0]
        struct.pack_into('<H',self.elf,offset+24+6,0)
        self.assertRaises(ValueError,audit_kernel,self.elf)


if __name__=='__main__':
    unittest.main()
