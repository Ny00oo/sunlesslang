"""Synthetic SUNBOOT v1 fixtures, independent of the installed firmware."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from boot_contract import validate

# Fixed offsets here intentionally do not use the decoder's structs or constants.
BASE = 0x110000
ROWS = [(0, 0x100000, 0), (0x100000, 0x8000, 2), (0x108000, 0x8000, 4),
        (BASE, 0x1000, 6), (0x111000, 0x4000, 5), (0x115000, 0x4000, 7),
        (0x119000, 0x1000, 8), (0x120000, 0xee0000, 1)]


def fixture(rows=ROWS):
    size = 64 + 24 * len(rows)
    header = struct.pack('<8sHHIII5Q', b'SUNBOOT\0', 1, 64, size, len(rows), 24,
                         BASE, 0x100010, 0x115000, 0x119000, 0)
    return bytearray(header + b''.join(struct.pack('<QQII', *row, 0) for row in rows))


class BootContract(unittest.TestCase):
    def test_map(self):
        regions = validate(fixture(), BASE)
        self.assertEqual(regions['free'], [(0x120000, 0x1000000)])
        self.assertEqual(regions['info'], [(BASE, BASE + 4096)])

    def test_headless_without_acpi(self):
        blob = fixture()
        struct.pack_into('<Q', blob, 48, 0)
        self.assertFalse(validate(blob, BASE)['display'])

    def test_truncation_and_trailing_data(self):
        blob = fixture()
        for i in range(len(blob)):
            with self.assertRaises(ValueError):
                validate(blob[:i], BASE)
        with self.assertRaises(ValueError):
            validate(blob + b'X', BASE)
        with self.assertRaises(ValueError):
            validate(blob, BASE + 4096)

    def test_header_and_record_fields(self):
        for offset, fmt, value in [(0,'B',1), (8,'H',2), (10,'H',63), (12,'I',64),
                                   (16,'I',0xffffffff), (20,'I',16), (24,'Q',0),
                                   (32,'Q',0x108000), (40,'Q',0x114ff0), (48,'Q',0x119ff0),
                                   (48,'Q',0x119001), (56,'Q',1), (80,'I',99), (84,'I',1)]:
            with self.subTest(offset=offset, value=value), self.assertRaises(ValueError):
                blob = fixture()
                struct.pack_into('<' + fmt, blob, offset, value)
                validate(blob, BASE)

    def test_region_rejections(self):
        for i, row in [(0,(0,4096,1)), (1,(0x100001,4096,2)), (1,(0x100000,0,2)),
                       (2,(0x107000,4096,4)), (2,(0x108000,4096,6)),
                       (4,(0x114000,4096,5)), (5,(0x115000,4096,0)),
                       (7,(0x120000,4096,0)), (7,(0x120000,2**64-4096,1)),
                       (7,(2**47,4096,1))]:
            rows = ROWS.copy()
            rows[i] = row
            with self.subTest(row=row), self.assertRaises(ValueError):
                validate(fixture(rows), BASE)

    def test_maximum_map(self):
        # 98,368 bytes require 25 pages. Keep the stack and tables where they are.
        rows = [r for r in ROWS if r[2] != 6]
        rows.append((0x1000000, 25 * 4096, 6))
        rows.extend((0x1100000 + i * 4096, 4096, 0) for i in range(4096 - len(rows)))
        blob = fixture(rows)
        struct.pack_into('<Q', blob, 24, 0x1000000)
        self.assertEqual(len(blob), 98368)
        self.assertEqual(validate(blob, 0x1000000)['info'], [(0x1000000, 0x1019000)])

    def test_permission_classes_and_upper_bound(self):
        rows = ROWS + [(0x1000000, 4096, 3), (2**47 - 4096, 4096, 9)]
        areas = validate(fixture(rows), BASE)
        self.assertEqual(areas['display'], [(2**47 - 4096, 2**47)])
        self.assertEqual(areas['rodata'], [(0x1000000, 0x1001000)])
        self.assertEqual(areas['free'], validate(fixture(), BASE)['free'])
        rows[-1] = (2**47 - 4096, 8192, 9)
        with self.assertRaisesRegex(ValueError, 'range'):
            validate(fixture(rows), BASE)

    def test_missing_and_duplicate_owners(self):
        for kind in (2, 5, 6, 7, 1, 8):
            with self.subTest(missing=kind), self.assertRaises(ValueError):
                validate(fixture([r for r in ROWS if r[2] != kind]), BASE)
        for kind in (5, 6, 9):
            with self.subTest(duplicate=kind), self.assertRaisesRegex(ValueError, 'duplicate'):
                validate(fixture(ROWS + [(0x1000000, 4096, kind), (0x1001000, 4096, kind)]), BASE)

    def test_single_bit_mutations_never_expand_beyond_limits(self):
        original = fixture()
        accepted = rejected = 0
        for bit in range(len(original) * 8):
            blob = original.copy()
            blob[bit // 8] ^= 1 << (bit % 8)
            try:
                areas = validate(blob, BASE)
            except ValueError:
                rejected += 1
                continue
            accepted += 1
            previous = 0
            for lo, hi in sorted(pair for ranges in areas.values() for pair in ranges):
                self.assertLessEqual(previous, lo)
                self.assertLess(lo, hi)
                self.assertLessEqual(hi, 2**47)
                previous = hi
        self.assertGreater(accepted, 0)
        self.assertGreater(rejected, 0)

    def test_map_storage_and_count_limits(self):
        more = [(0x1000000 + i * 4096, 4096, 0) for i in range(4097 - len(ROWS))]
        with self.assertRaisesRegex(ValueError, 'info'):
            validate(fixture(ROWS + more[:200]), BASE)
        with self.assertRaisesRegex(ValueError, 'length'):
            validate(fixture(ROWS + more), BASE)


if __name__ == '__main__':
    unittest.main()
