"""External modules for the M17.10 QEMU regression suite."""
import hashlib
from pathlib import Path
import struct


def cases():
    fixture = Path(__file__).resolve().parents[1]/'examples/native/Native.slb.hex'
    sample = bytes.fromhex(fixture.read_text())
    assert len(sample) == 606 and sample[:4] == b'SLB4'

    def change(*fields):
        body = bytearray(sample[:-32])
        for offset, value in fields:
            struct.pack_into('<I', body, offset, value)
        return body + hashlib.sha256(body).digest()

    def op(pc):
        return 94 + pc*16

    yield 'vm-base', sample, 0, 385, 195
    yield 'vm-twelve', change((op(9)+4,12)), 0, 650, 231
    yield 'vm-short', sample[:20], 1, 0, 0
    yield 'vm-hash', sample[:-1]+bytes([sample[-1]^1]), 2, 0, 0
    yield 'vm-effect', change((82,1)), 3, 0, 0
    yield 'vm-api', change((op(4),31),(op(4)+4,0)), 3, 0, 0
    yield 'vm-jump', change((op(11)+4,0)), 1, 0, 0
    yield 'vm-type', change((op(4),1)), 4, 0, 0
    yield 'vm-loop', change((op(4),21),(op(4)+4,4)), 5, 0, 100000
    yield 'vm-depth', change((op(4),22)), 6, 0, 16
    yield 'vm-overflow', change((op(0),0),(op(0)+4,2147483647),(op(1),0),(op(1)+4,2)), 7, 0, 14
    yield 'vm-zero', change((op(1),0),(op(2),8)), 8, 0, 14
    yield 'vm-budget', change((8,241)), 9, 0, 0
