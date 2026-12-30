"""Check both sides of the v1/v2 boundary, without firmware."""
import struct
import unittest
from m17_0_boot import BASE, ROWS, fixture
from boot_contract import validate, validate_video


def video():
    data = fixture(ROWS + [(0x80000000, 0x300000, 9)])
    data.extend(struct.pack('<QQIIII', 0x80000000, 0x300000, 1024, 768, 1024, 1))
    struct.pack_into('<H', data, 8, 2)
    struct.pack_into('<I', data, 12, len(data))
    return data


class DisplayContract(unittest.TestCase):
    def test_versions(self):
        self.assertEqual(validate_video(video(), BASE)[1], (1024, 768, 1024, 1))
        with self.assertRaises(ValueError):
            validate(video(), BASE)
        with self.assertRaises(ValueError):
            validate_video(fixture(), BASE)

    def test_invalid(self):
        for offset, fmt, n in [(-32, 'Q', BASE), (-24, 'Q', 0x2fffff), (-16, 'I', 0),
                               (-12, 'I', 2**32-1), (-8, 'I', 1023), (-4, 'I', 3),
                               (-40, 'I', 1), (-56, 'Q', BASE)]:
            data = video()
            struct.pack_into('<' + fmt, data, offset, n)
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                validate_video(data, BASE)

    def test_lengths(self):
        data = video()
        for i in range(len(data)):
            with self.assertRaises(ValueError):
                validate_video(data[:i], BASE)
        with self.assertRaises(ValueError):
            validate_video(data+b'x', BASE)


if __name__ == '__main__':
    unittest.main()
