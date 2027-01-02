"""Build and validate deterministic Sunless application packages without launching them."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import struct
import subprocess
import sys
import tempfile
import unicodedata

ROOT = Path(__file__).resolve().parents[1]
VM = ROOT / ("sunless-vm.exe" if os.name == "nt" else "sunless-vm")
MAGIC = b"SUNAPP\x01\n"
HEADER = struct.Struct("<8sI")
MIB = 1024 * 1024
MAX_MANIFEST = 256 * 1024
MAX_DATA = 64 * MIB
MAX_ASSETS = 512
LIMITS = {"steps": 2**64 - 1, "max_frames": 128, "heap_mib": 32,
          "timeout_ms": 86400000, "native_calls": 2**64 - 1, "io_bytes": 2**64 - 1}
FIELDS = {"format", "id", "version", "title", "author", "license", "api",
          "entry", "permissions", "limits", "assets"}
PERMISSIONS = {"console.write", "fs.read", "fs.write"}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def encode(obj):
    return json.dumps(obj, sort_keys=True, ensure_ascii=False, separators=(",", ":"),
                      allow_nan=False).encode("utf-8")


def unique(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, "duplicate JSON key")
        result[key] = value
    return result


def decode(raw):
    return json.loads(raw.decode("utf-8"), object_pairs_hook=unique)


def fields(obj, keys):
    require(type(obj) is dict and obj.keys() == keys, "missing or unknown manifest fields")


def label(value):
    require(type(value) is str and 0 < len(value) <= 160 and value == value.strip()
            and value.isprintable() and unicodedata.normalize("NFC", value) == value,
            "invalid title, author or license")


def asset_path(name, aliases):
    require(type(name) is str and 0 < len(name) <= 180, "invalid asset name")
    parts = name.split("/")
    require(len(parts) <= 12, "asset nesting limit")
    for part in parts:
        require(re.fullmatch(r"[A-Za-z0-9_-][A-Za-z0-9_.-]{0,62}", part)
                and not part.endswith(".") and not re.fullmatch(
                    r"con|prn|aux|nul|com[0-9]|lpt[0-9]", part.split(".")[0].lower()),
                "invalid asset path")
    for i in range(1, len(parts)+1):
        path = "/".join(parts[:i])
        item = (path, i == len(parts))
        require(aliases.setdefault(path.lower(), item) == item, "asset alias or file conflict")


def descriptor(record, maximum):
    fields(record, {"size", "sha256"})
    require(type(record["size"]) is int and 0 <= record["size"] <= maximum, "invalid size")
    require(type(record["sha256"]) is str and re.fullmatch("[0-9a-f]{64}", record["sha256"]),
            "invalid SHA-256")


def validate(m, packed):
    fields(m, FIELDS | ({"bytecode"} if packed else set()))
    require(type(m["format"]) is int and m["format"] == 1, "unsupported format")
    require(type(m["id"]) is str and re.fullmatch("[a-z0-9_-]{1,30}", m["id"]), "invalid app id")
    require(type(m["version"]) is str and re.fullmatch(
        r"(?:0|[1-9][0-9]{0,8})(?:\.(?:0|[1-9][0-9]{0,8})){2}", m["version"]), "invalid version")
    require(m["api"] in ("1.4.0", "1.5.0", "1.6.0", "1.7.0", "1.8.0", "1.9.0", "1.10.0", "1.11.0", "1.12.0", "1.13.0", "1.14.0", "1.15.0", "1.16.0", "1.17.0", "1.18.0", "1.19.0", "1.20.0") and m["entry"] == "Main", "unsupported API or entry")
    for key in ("title", "author", "license"):
        label(m[key])
    perms = m["permissions"]
    require(type(perms) is list and all(type(p) is str and p in PERMISSIONS for p in perms)
            and perms == sorted(set(perms)), "invalid, repeated or unsorted permissions")
    fields(m["limits"], LIMITS.keys())
    for key, limit in LIMITS.items():
        n = m["limits"][key]
        require(type(n) is int and 1 <= n <= limit, "invalid limit: " + key)
    assets = m["assets"]
    require(type(assets) is dict and len(assets) <= MAX_ASSETS, "invalid asset collection")
    aliases = {}
    for name, row in assets.items():
        asset_path(name, aliases)
        fields(row, {"license", "author", "data"} if packed else {"license", "author"})
        label(row["license"])
        label(row["author"])
        if packed:
            descriptor(row["data"], MAX_DATA)
    if packed:
        descriptor(m["bytecode"], 16 * MIB)


def read_file(path, maximum):
    info = path.lstat()
    require(stat.S_ISREG(info.st_mode) and not getattr(info, "st_file_attributes", 0) & 1024,
            "expected regular file")
    require(info.st_size <= maximum, "file size limit")
    with path.open("rb") as stream:
        raw = stream.read(info.st_size + 1)
    require(len(raw) == info.st_size, "file changed during read")
    return raw


def local_file(root, name, maximum):
    path = root
    for part in name.split("/"):
        path = path / part
        info = path.lstat()
        require(not stat.S_ISLNK(info.st_mode) and
                not getattr(info, "st_file_attributes", 0) & 1024, "links are not allowed")
    require(path.resolve().is_relative_to(root), "file outside project")
    return read_file(path, maximum)


def check_main(code, manifest):
    # The VM receives only the verified payload and no guest permissions.
    with tempfile.TemporaryDirectory() as tmp:
        Path(tmp, "main.slb").write_bytes(code)
        proc = subprocess.run([VM, "--require-api", manifest["api"], "app-info", "main.slb"],
                              cwd=tmp, capture_output=True, timeout=30)
    words = proc.stdout.decode("ascii").split()
    require(proc.returncode == 0 and words[:2] == ["SLB4", "Main"] and len(words) >= 3
            and words[2] in ("I32", "Result<Unit,IoError>"), "VM rejected bytecode or Main")
    require(words[3:] == manifest["permissions"], "permissions differ from Main effects")


def describe(data):
    return {"size": len(data), "sha256": digest(data)}


def build(config, source=None, *, bytecode=None):
    root = config.parent.resolve()
    m = decode(read_file(config, MAX_MANIFEST))
    validate(m, False)
    if bytecode is not None:
        require(source is None and type(bytecode) is bytes and len(bytecode) <= 16 * MIB,
                "invalid compiled input")
        code = bytecode
    elif source is None:
        code = local_file(root, "main.slb", 16 * MIB)
    else:
        from sunlessc import compile_module
        with tempfile.TemporaryDirectory() as tmp:
            target = Path(tmp, "main.slb")
            compile_module(source, target, None, VM, ROOT / "compiler_sun/driver.slb")
            code = read_file(target, 16 * MIB)
    check_main(code, m)
    m["bytecode"] = describe(code)
    payload = bytearray(code)
    for name, row in sorted(m["assets"].items()):
        blob = local_file(root, "assets/" + name, MAX_DATA - len(payload))
        row["data"] = describe(blob)
        payload.extend(blob)
    raw = encode(m)
    require(len(raw) <= MAX_MANIFEST, "manifest size limit")
    body = HEADER.pack(MAGIC, len(raw)) + raw + payload
    return body + hashlib.sha256(body).digest()


def verify(path, expected=None):
    raw = read_file(path, HEADER.size + MAX_MANIFEST + MAX_DATA + 32)
    m, checksum, _, _ = snapshot(raw, expected)
    return m, checksum


def snapshot(raw, expected=None):
    """Validate and retain views of the exact immutable bytes used for launch."""
    require(len(raw) >= HEADER.size + 32, "truncated package")
    if expected is not None:
        require(digest(raw) == expected, "external digest mismatch")
    magic, size = HEADER.unpack_from(raw)
    require(magic == MAGIC, "unsupported package header")
    body = memoryview(raw)[:-32]
    require(hashlib.sha256(body).digest() == raw[-32:], "package digest mismatch")
    pos = HEADER.size + size
    require(size <= MAX_MANIFEST and pos <= len(body) and len(body)-pos <= MAX_DATA,
            "invalid package lengths")
    manifest = raw[HEADER.size:pos]
    m = decode(manifest)
    validate(m, True)
    require(encode(m) == manifest, "noncanonical manifest")

    def consume(row):
        nonlocal pos
        end = pos + row["size"]
        require(end <= len(body), "truncated payload")
        chunk = body[pos:end]
        require(digest(chunk) == row["sha256"], "payload digest mismatch")
        pos = end
        return chunk

    code = consume(m["bytecode"])
    assets = {name: consume(m["assets"][name]["data"]) for name in sorted(m["assets"])}
    require(pos == len(body), "unexpected trailing data")
    check_main(code, m)
    return m, digest(raw), code, assets


def publish(out, data):
    # Write completely before publishing. Both publication paths refuse existing files.
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        staged = Path(tmp, "package")
        with staged.open("xb") as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        verify(staged, digest(data))
        if os.name == "nt":
            os.rename(staged, out)
        else:
            os.link(staged, out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    pack = commands.add_parser("pack")
    pack.add_argument("config", type=Path)
    pack.add_argument("output", type=Path)
    pack.add_argument("--source", type=Path, help="compile a source graph instead of using main.slb")
    for name in ("verify", "inspect"):
        sub = commands.add_parser(name)
        sub.add_argument("package", type=Path)
        sub.add_argument("--expect-sha256")
    convert = commands.add_parser("convert")
    convert.add_argument("source", type=Path)
    convert.add_argument("output", type=Path)
    import lifecycle
    lifecycle.register(commands)
    args = parser.parse_args()
    try:
        if args.command == "convert":
            from interchange import convert
            convert(args.source, args.output)
            return 0
        if args.command not in ("pack", "verify", "inspect"):
            return lifecycle.run(args)
        if args.command == "pack":
            data = build(args.config, args.source)
            publish(args.output, data)
            checksum = digest(data)
        else:
            m, checksum = verify(args.package, args.expect_sha256)
            if args.command == "inspect":
                print(json.dumps(m, sort_keys=True, indent=2))
                return 0
        print("OK SUNAPP1", checksum)
        return 0
    except (OSError, ValueError, RecursionError, subprocess.SubprocessError) as error:
        print("SUNAPP:", error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.modules["sunapp"] = sys.modules[__name__]
    sys.exit(main())
