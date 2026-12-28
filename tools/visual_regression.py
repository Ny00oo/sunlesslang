"""Exact RGB fixtures. Ordinary tests never write to the reference directory."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

from benchmark import WIN
from compare_render import PROFILES

W, H = 600, 400
SIZE = W*H*3
GOLDEN = Path("tests/visual")
SIGNATURE = b"\x89PNG\r\n\x1a\n"
HEADER = struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)


def chunk(tag, data):
    return struct.pack(">I", len(data))+tag+data+struct.pack(">I", zlib.crc32(tag+data))


def png(rgb):
    if len(rgb) != SIZE:
        raise ValueError("invalid RGB buffer")
    rows = b"".join(b"\0"+rgb[i:i+3*W] for i in range(0, SIZE, 3*W))
    return SIGNATURE+chunk(b"IHDR", HEADER)+chunk(b"IDAT", zlib.compress(rows, 9))+chunk(b"IEND", b"")


def decode(blob):
    # Accept only our fixed RGB8, single-IDAT, unfiltered fixture format.
    prefix = SIGNATURE+chunk(b"IHDR", HEADER)
    if not blob.startswith(prefix) or len(blob) < len(prefix)+24:
        raise ValueError("bad reference dimensions or header")
    data = blob[len(prefix)+8:-16]
    if blob[len(prefix):] != chunk(b"IDAT", data)+chunk(b"IEND", b""):
        raise ValueError("bad reference checksum")
    decoder = zlib.decompressobj()
    raw = decoder.decompress(data, SIZE+H+1)
    if not decoder.eof or decoder.unused_data or len(raw) != SIZE+H or any(raw[::3*W+1]):
        raise ValueError("invalid reference raster")
    return b"".join(raw[i+1:i+1+3*W] for i in range(0, len(raw), 3*W+1))


def difference(expected, actual):
    if len(expected) != SIZE or len(actual) != SIZE:
        raise ValueError("truncated frame")
    if expected == actual:
        return dict(changed=0, maximum=0, bounds=None), None
    mask = bytearray(SIZE)
    left, top, right, bottom = W, H, 0, 0
    count = peak = 0
    for i in range(0, SIZE, 3):
        if expected[i:i+3] == actual[i:i+3]:
            continue
        y, x = divmod(i//3, W)
        left, top = min(left, x), min(top, y)
        right, bottom = max(right, x), max(bottom, y)
        peak = max(peak, *(abs(expected[i+k]-actual[i+k]) for k in range(3)))
        mask[i:i+3] = b"\xff\x30\x60"
        count += 1
    return dict(changed=count, maximum=peak, bounds=[left, top, right, bottom]), png(mask)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--capture", type=Path, help="write candidates to a new directory without accepting them")
    parser.add_argument("--output", type=Path, default=Path(".tmp/visual"))
    args = parser.parse_args()
    out = args.capture or args.output
    if out.resolve() == GOLDEN.resolve():
        parser.error("keep references separate")
    out.mkdir(parents=True, exist_ok=args.capture is None)
    Path(".tmp").mkdir(exist_ok=True)
    stats = {}
    with tempfile.TemporaryDirectory(dir=".tmp") as tmp:
        exe = Path(tmp)/("visual.exe" if WIN else "visual")
        subprocess.run(["gcc", "-std=c17", "-Wall", "-Wextra", "-Werror", "-O2",
                        "-ffp-contract=off", "-Iruntime", "-Icompiler", "tests/visual.c",
                        "runtime/raster2d.c", "runtime/raster3d.c", "-o", exe, "-lm"], check=True)
        for name, (scale, lights, shadows, mode) in PROFILES.items():
            rgb = subprocess.check_output([exe, str(scale), lights, shadows, mode], timeout=60)
            (out/(name+".png")).write_bytes(png(rgb))
            if args.capture:
                continue
            ref = GOLDEN/(("full" if name == "scalar" else name)+".png")
            stats[name], mask = difference(decode(ref.read_bytes()), rgb)
            diff = out/(name+"-diff.png")
            if mask:
                diff.write_bytes(mask)
            print(name, stats[name])
    if not args.capture:
        (out/"report.json").write_text(json.dumps(stats, indent=2)+"\n", encoding="utf8")
        if any(s["changed"] for s in stats.values()):
            raise SystemExit("visual regression: inspect "+str(out))


if __name__ == "__main__":
    main()
