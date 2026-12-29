"""Bounded interchange between explicit host files and Sunless data buffers."""
import codecs
import csv
import io
import json
import math
import os
from pathlib import Path
import re
import stat
import struct
import subprocess
import tempfile
import zlib

from sunapp import MIB, VM, digest, require, unique

MAX_FILE = 8 * MIB
MAX_SLOT = MAX_FILE - 60
MAX_TEXT = MIB
MAX_PIXELS = 1024 * 1024
PNG = b"\x89PNG\r\n\x1a\n"
FORMATS = {".txt": "txt", ".json": "json", ".csv": "csv",
           ".png": "slas", ".slas": "slas", ".wav": "wav", ".aiff": "wav", ".aif": "wav"}


def text_value(raw):
    require(len(raw) <= MAX_TEXT, "text exceeds 1 MiB")
    encoding = "utf-16" if raw.startswith((codecs.BOM_UTF16_LE, codecs.BOM_UTF16_BE)) else "utf-8-sig"
    text = raw.decode(encoding)
    require(not re.search(r"[\x00-\x08\x0b\x0c\x0e-\x1f\x7f-\x9f]", text), "text control character")
    require(len(text.encode()) <= MAX_TEXT, "UTF-8 size limit")
    return text


def structured(text):
    # Bound depth and structural tokens before allocating the JSON tree.
    quoted = escaped = False
    depth = tokens = 0
    for ch in text:
        if quoted:
            if not escaped and ch == '"':
                quoted = False
            escaped = not escaped and ch == "\\"
        elif ch == '"':
            quoted = True
        elif ch in "{}[],:":
            tokens += 1
            depth += int(ch in "{[") - int(ch in "}]")
            require(0 <= depth <= 48 and tokens <= 100000, "JSON complexity limit")

    def number(token):
        require(len(token) <= 128 and math.isfinite(float(token)), "invalid JSON number")
        return token

    value = json.loads(text, object_pairs_hook=unique, parse_int=number,
                       parse_float=number, parse_constant=number)
    # Reject isolated surrogate escapes, while preserving numeric spelling.
    json.dumps(value, ensure_ascii=False).encode("utf-8")
    return text.encode()


def table(text):
    stream = io.StringIO(newline="")
    writer = csv.writer(stream, lineterminator="\r\n")
    width = cells = 0
    try:
        for i, row in enumerate(csv.reader(io.StringIO(text, newline=""), strict=True)):
            width = width or len(row)
            cells += len(row)
            require(i < 10000 and 0 < width <= 256 and len(row) == width and cells <= 100000,
                    "invalid CSV dimensions")
            for field in row:
                require(len(field) <= 16384, "CSV field too long")
                prefix = field.lstrip()
                require(not field.startswith(("\t", "\r", "\n")) and
                        (not prefix.startswith(("=", "+", "-", "@", "＝", "＋", "－", "＠")) or
                         re.fullmatch(r"[+-][0-9]+(?:\.[0-9]+)?", prefix)), "unsafe CSV formula")
            writer.writerow(row)
    except csv.Error as error:
        raise ValueError("invalid CSV") from error
    result = stream.getvalue().encode()
    require(width and len(result) <= MAX_TEXT, "empty or oversized CSV")
    return result


def dimensions(w, h):
    require(0 < w <= 4096 and 0 < h <= 4096 and w*h <= MAX_PIXELS, "image dimensions")


def slas(data):
    require(len(data) >= 28 and data[:8] == b"SLAS\x01\x02\x00\x00" and
            data[12:16] != bytes(4) and data[16:20] == b"RGBA", "invalid SLAS header")
    w, h = struct.unpack_from("<II", data, 20)
    dimensions(w, h)
    require(len(data) == 28 + w*h*4 and int.from_bytes(data[8:12], "little") == len(data)-16,
            "SLAS payload length")
    return w, h, data[28:]


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))


def png_write(data):
    w, h, rgba = slas(data)
    stride = 4*w
    rows = b"".join(b"\0" + rgba[i:i+stride] for i in range(0, len(rgba), stride))
    header = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    return PNG + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")


def unfilter(rows, w, h, channels, colors):
    stride = w*channels
    prev = bytes(stride)
    pixels = bytearray()
    for y in range(h):
        start = y*(stride+1)
        mode = rows[start]
        require(mode <= 4, "invalid PNG filter")
        line = bytearray(rows[start+1:start+1+stride])
        if mode:
            for j in range(stride):
                a = line[j-channels] if j >= channels else 0
                b = prev[j]
                if mode == 4:
                    c = prev[j-channels] if j >= channels else 0
                    da, db, dc = abs(b-c), abs(a-c), abs(a+b-2*c)
                    predict = a if da <= db and da <= dc else b if db <= dc else c
                else:
                    predict = a if mode == 1 else b if mode == 2 else (a+b)//2
                line[j] = (line[j] + predict) & 255
        prev = line
        if colors is not None:
            for k in line:
                require(k < len(colors), 'invalid palette index')
                pixels.extend(colors[k])
        elif channels == 4:
            pixels.extend(line)
        else:
            for j in range(0, stride, channels):
                if channels == 3:
                    pixels.extend(line[j:j+3])
                else:
                    pixels.extend([line[j]] * 3)
                pixels.append(line[j+1] if channels == 2 else 255)
    return bytes(pixels)


def png_read(raw):
    require(raw.startswith(PNG), "invalid PNG signature")
    pos = 8
    compressed = bytearray()
    palette = alpha = None
    started = False
    ended = closed = False
    for index in range(4096):
        require(pos + 12 <= len(raw), "truncated PNG")
        n, tag = struct.unpack_from(">I4s", raw, pos)
        pos += 8
        require(pos+n+4 <= len(raw), "bad PNG chunk size")
        data = raw[pos:pos+n]
        pos += n
        require(zlib.crc32(tag+data) == int.from_bytes(raw[pos:pos+4], "big"), "PNG CRC")
        pos += 4
        if not index:
            require(tag == b"IHDR" and n == 13, "invalid PNG header")
            w, h, bits, color, comp, filt, interlace = struct.unpack(">IIBBBBB", data)
            dimensions(w, h)
            require(bits == 8 and color in (0, 2, 3, 4, 6) and not (comp or filt or interlace),
                    "unsupported PNG profile")
            channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[color]
        elif tag == b"PLTE":
            require(color in (2, 3, 6) and not started and palette is None
                    and 0 < n <= 768 and n % 3 == 0, "invalid palette")
            palette = data
        elif tag == b"tRNS":
            require(color == 3 and palette and not started and alpha is None
                    and 0 < n <= len(palette)//3, "unsupported transparency")
            alpha = data
        elif tag == b"IDAT":
            started = True
            require(not closed, "non-contiguous PNG data")
            compressed.extend(data)
        elif tag == b"IEND":
            require(n == 0 and pos == len(raw), "invalid PNG end")
            ended = True
            break
        else:
            require(re.fullmatch(b"[a-z][A-Za-z][A-Z][A-Za-z]", tag) and
                    tag not in (b"tRNS", b"acTL", b"fcTL", b"fdAT"), "unsupported PNG chunk")
            closed = closed or started
    require(ended and compressed, "incomplete PNG")
    amount = (w*channels+1)*h
    decoder = zlib.decompressobj()
    try:
        rows = decoder.decompress(compressed, amount+1)
    except zlib.error as error:
        raise ValueError("invalid PNG compression") from error
    require(len(rows) == amount and decoder.eof and not decoder.unused_data, "invalid PNG data size")
    colors = None
    if color == 3:
        require(palette, "missing PNG palette")
        alpha = (alpha or b"").ljust(len(palette)//3, b"\xff")
        colors = [palette[i*3:i*3+3] + bytes([a]) for i, a in enumerate(alpha)]
    pixels = unfilter(rows, w, h, channels, colors)
    return (b"SLAS\x01\x02\x00\x00" + struct.pack("<I", len(pixels)+12) +
            b"IMAGRGBA" + struct.pack("<II", w, h) + pixels)


def audio_chunks(raw, aiff):
    endian = "big" if aiff else "little"
    require(len(raw) >= 12 and raw[:4] == (b"FORM" if aiff else b"RIFF") and
            raw[8:12] == (b"AIFF" if aiff else b"WAVE") and
            int.from_bytes(raw[4:8], endian) == len(raw)-8, "invalid audio header")
    wanted = (b"COMM", b"SSND") if aiff else (b"fmt ", b"data")
    found = {}
    pos = 12
    for _ in range(1024):
        if pos == len(raw):
            break
        require(pos+8 <= len(raw), "truncated audio chunk")
        tag = raw[pos:pos+4]
        n = int.from_bytes(raw[pos+4:pos+8], endian)
        pos += 8
        require(pos+n+(n & 1) <= len(raw), "invalid audio chunk size")
        if tag in wanted:
            require(tag not in found, "duplicate audio chunk")
            found[tag] = raw[pos:pos+n]
        pos += n + (n & 1)
    require(pos == len(raw) and len(found) == 2, "incomplete audio file")
    return (found[k] for k in wanted)


def extended_rate(rate):
    exponent = rate.bit_length()-1
    return struct.pack(">HQ", 16383+exponent, rate << (63-exponent))


def swap_samples(data, width):
    out = bytearray(len(data))
    for i in range(width):
        out[i::width] = data[width-1-i::width]
    return bytes(out)


def audio(raw, source_aiff, target_aiff):
    fmt, samples = audio_chunks(raw, source_aiff)
    if source_aiff:
        require(len(fmt) == 18 and samples[:8] == bytes(8), "unsupported AIFF layout")
        channels, frames, bits, exp, fraction = struct.unpack(">HIHHQ", fmt)
        require(16395 <= exp <= 16400, "invalid AIFF rate")
        rate = fraction >> (63-(exp-16383))
        require(rate and extended_rate(rate) == fmt[8:], "non-integral AIFF rate")
        samples = samples[8:]
        require(bits in (16, 24, 32) and frames*channels*(bits//8) == len(samples),
                "invalid AIFF frames")
    else:
        require(len(fmt) == 16 or len(fmt) == 18 and fmt[16:] == bytes(2), "unsupported WAV layout")
        kind, channels, rate, speed, align, bits = struct.unpack_from("<HHIIHH", fmt)
        require(kind == 1 and bits in (8, 16, 24, 32) and align == channels*(bits//8)
                and speed == rate*align, "invalid WAV format")
    stride = channels*(bits//8)
    require(channels in (1, 2) and 8000 <= rate <= 192000 and samples and
            len(samples) % stride == 0 and len(samples)//(bits//8)*2 <= MAX_FILE,
            "unsupported PCM dimensions")
    if target_aiff != source_aiff:
        require(bits != 8, "8-bit AIFF not supported")
        samples = swap_samples(samples, bits//8)
    size = len(samples)
    padded = samples + bytes(size & 1)
    if target_aiff:
        fmt = struct.pack(">HIH", channels, size//stride, bits) + extended_rate(rate)
        body = b"AIFFCOMM" + struct.pack(">I", 18) + fmt + b"SSND" + struct.pack(">III", size+8, 0, 0)
        return b"FORM" + struct.pack(">I", len(body)+len(padded)) + body + padded
    fmt = struct.pack("<IHHIIHH", 16, 1, channels, rate, rate*stride, stride, bits)
    body = b"WAVEfmt " + fmt + b"data" + struct.pack("<I", size)
    return b"RIFF" + struct.pack("<I", len(body)+len(padded)) + body + padded


def transform(raw, source, target):
    require(len(raw) <= MAX_FILE and source in FORMATS and target in FORMATS
            and FORMATS[source] == FORMATS[target], "unsupported conversion")
    kind = FORMATS[source]
    if kind == "slas":
        data = png_read(raw) if source == ".png" else raw
        slas(data)
        result = png_write(data) if target == ".png" else data
    elif kind == "wav":
        result = audio(raw, source != ".wav", target != ".wav")
    else:
        text = text_value(raw)
        result = structured(text) if kind == "json" else table(text) if kind == "csv" else text.encode()
    require(len(result) <= MAX_FILE, "output too large")
    return result


def checked_path(path):
    # The host selects an explicit file; never follow links or device aliases.
    require(".." not in path.parts, "parent traversal not allowed")
    path = path.absolute()
    if os.name == "nt":
        require(re.fullmatch("[a-zA-Z]:", path.drive), "select a local drive")
    for part in path.parts[1:]:
        require(not re.fullmatch(r"(?i:con|prn|aux|nul|com[0-9¹²³]|lpt[0-9¹²³]|conin\$|conout\$)",
                                 part.split(".")[0].rstrip()) and ":" not in part
                and not part.endswith((" ", ".")), "unsafe path component")
    for parent in path.parents:
        info = parent.lstat()
        require(stat.S_ISDIR(info.st_mode) and not getattr(info, "st_file_attributes", 0) & 1024,
                "linked or invalid parent")
    return path


def read_file(path, maximum):
    before = path.lstat()
    require(stat.S_ISREG(before.st_mode) and not getattr(before, "st_file_attributes", 0) & 1024,
            "select a regular file")
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
    with os.fdopen(os.open(path, flags | getattr(os, "O_NONBLOCK", 0)), "rb") as stream:
        info = os.fstat(stream.fileno())
        require(os.path.samestat(before, info) and info.st_size <= maximum, "file changed or too large")
        raw = stream.read(info.st_size+1)
        require(len(raw) == info.st_size, "file size changed")
        return raw


def publish(path, data):
    require(not os.path.lexists(path), "output already exists")
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        stage = Path(tmp, "validated")
        with stage.open("xb") as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        if os.name == "nt":
            os.rename(stage, path)
        else:
            os.link(stage, path)


def convert(src, dst):
    source, target = checked_path(src), checked_path(dst)
    result = transform(read_file(source, MAX_FILE), source.suffix.lower(), target.suffix.lower())
    publish(target, result)
    print("OK", len(result), digest(result))


def transfer(args, folder, scope, manifest, saves):
    path = checked_path(args.file)
    require(not path.is_relative_to(folder.parent), "select a file outside the application store")
    ext = path.suffix.lower()
    require(ext in FORMATS, "unsupported file extension")
    native = "." + FORMATS[ext]
    importing = args.command == "import"
    need = "fs.read" if importing else "fs.write"
    require(need in manifest["permissions"], "application must declare " + need)
    cmd = [VM, "--save-root", saves, "--save-app", scope]
    data = None
    if importing:
        data = transform(read_file(path, MAX_FILE), ext, native)
        require(len(data) <= MAX_SLOT, "slot size limit")
        cmd.extend(["slot-replace" if args.replace else "slot-create", args.slot, str(len(data))])
    else:
        cmd.extend(["slot-get", args.slot])
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        result = subprocess.run(cmd, input=data, capture_output=True, timeout=30, cwd=tmp)
    require(result.returncode == 0, "slot transfer failed: check occupancy, quota and slot integrity")
    if not importing:
        data = transform(result.stdout, native, ext)
        publish(path, data)
    print("OK", args.command, args.slot, len(data), digest(data))
    return 0
