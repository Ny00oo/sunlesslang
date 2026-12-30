"""Host-only M17.0 reference decoder. No firmware access or machine boot."""
from struct import Struct

HEADER = Struct('<8sHHIIIQQQQQ')
REGION = Struct('<QQII')
MAGIC = b'SUNBOOT\0'
PAGE = 4096
MAX_REGIONS = 4096
LIMIT = 1 << 47
KINDS = ('reserved', 'free', 'code', 'rodata', 'data', 'stack',
         'info', 'tables', 'acpi', 'display')
SINGLE = ('stack', 'info', 'display')


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def validate(blob, physical):
    """Check a bounded byte snapshot against the address supplied by the loader."""
    require(HEADER.size <= len(blob) <= HEADER.size + MAX_REGIONS * REGION.size, 'length')
    magic, version, header, size, count, stride, base, entry, top, rsdp, flags = HEADER.unpack_from(blob)
    require(magic == MAGIC and version == 1 and not flags, 'version')
    require(header == HEADER.size and stride == REGION.size, 'layout')
    require(1 <= count <= MAX_REGIONS and size == len(blob) == header + count * stride, 'count')
    require(base == physical, 'address')
    previous = 0
    areas = {kind: [] for kind in KINDS}
    for lo, length, kind, reserved in REGION.iter_unpack(memoryview(blob)[header:]):
        require(kind < len(KINDS) and not reserved, 'kind')
        require(length and not (lo % PAGE or length % PAGE), 'alignment')
        require(lo >= previous and lo < LIMIT and length <= LIMIT - lo, 'range')
        previous = lo + length
        name = KINDS[kind]
        require(lo or name == 'reserved', 'zero page')
        areas[name].append((lo, previous))
    for name in SINGLE:
        require(len(areas[name]) <= 1, 'duplicate')
    for name in ('stack', 'info', 'code', 'tables', 'free'):
        require(areas[name], 'missing ' + name)
    start, end = areas['info'][0]
    require(start == base and size <= end - start, 'info')
    start, end = areas['stack'][0]
    require(top == end and end - start >= 4 * PAGE and top < LIMIT, 'stack')
    require(any(a <= entry < b for a, b in areas['code']), 'entry')
    if rsdp:
        require(not rsdp % 16 and any(a <= rsdp and rsdp + 36 <= b for a, b in areas['acpi']), 'rsdp')
    return areas


DISPLAY = Struct('<QQIIII')


def validate_video(blob, physical):
    """Validate the v2 extension, preserving strict v1 decoding."""
    require(96 <= len(blob) <= 64+4096*24+32, 'video length')
    header = list(HEADER.unpack_from(blob))
    require(header[1] == 2 and header[3] == len(blob), 'video version')
    header[1] = 1
    header[3] -= DISPLAY.size
    areas = validate(HEADER.pack(*header)+blob[64:-DISPLAY.size], physical)
    require(areas['info'][0][1]-physical >= len(blob), 'video storage')
    base, size, w, h, stride, fmt = DISPLAY.unpack_from(blob, len(blob)-DISPLAY.size)
    require(0 < w <= 4096 and 0 < h <= 4096 and w <= stride <= 8192, 'geometry')
    require(fmt in (0, 1) and 4*stride*h <= size <= 32*1024*1024, 'pixels')
    require(areas['display'] == [(base, base+((size+4095)//4096)*4096)], 'aperture')
    return areas, (w, h, stride, fmt)
