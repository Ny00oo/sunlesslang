"""Package a trusted x86_64 musl build and its runtime files into one offline zipapp."""
import argparse
import json
import shutil
import tempfile
from pathlib import Path
import zipfile

import benchmark as bench

ENTRY = """import platform, subprocess, sys, tempfile, zipfile
from pathlib import Path
if not sys.platform.startswith("linux") or platform.machine() != "x86_64":
    sys.exit("Linux x86_64 szükséges.")
with tempfile.TemporaryDirectory(dir=".") as tmp:
    root = Path(tmp).resolve()
    with zipfile.ZipFile(sys.argv[0]) as bundle:
        bundle.extractall(root)
    (root / "ld-musl-x86_64.so.1").chmod(0o700)
    (root / "engine").chmod(0o700)
    sys.exit(subprocess.call([sys.executable, "-B", root / "hardware.py", *sys.argv[1:]]))
"""


def build(stage):
    """Build on Alpine x86_64 with license files supplied in stage."""
    if bench.output("gcc", "-dumpmachine") != "x86_64-alpine-linux-musl":
        raise ValueError("Build with Alpine x86_64 GCC")
    for path in ("/lib/ld-musl-x86_64.so.1", "/usr/lib/libcrypto.so.3"):
        shutil.copyfile(path, stage / Path(path).name)
    Path(".tmp").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=".tmp") as tmp:
        exe, module, config = bench.build(Path(".tmp") / Path(tmp).name)
        control = json.loads(Path("docs/benchmarks/m12.5-windows.json").read_bytes())
        config["expected"] = {s: control["series"][0]["full"][s]["frames"] for s in bench.SCENES}
        config["engine"] = bench.digest(exe.read_bytes())
        for file in exe, module:
            shutil.copyfile(file, stage / file.name)
        (stage / "build.json").write_text(json.dumps(config, indent=2), encoding="utf8")


def package(stage, target):
    build = json.loads((stage / "build.json").read_bytes())
    for name, key in (("engine", "engine"), ("Frame.slb", "bytecode")):
        if bench.digest((stage / name).read_bytes()) != build[key]:
            raise ValueError(name)
    with zipfile.ZipFile(target, "x", compression=zipfile.ZIP_DEFLATED) as out:
        out.writestr("__main__.py", ENTRY)
        for name in ("engine", "Frame.slb", "build.json", "ld-musl-x86_64.so.1",
                     "libcrypto.so.3", "musl-COPYRIGHT", "openssl-LICENSE", "NOTICE"):
            out.write(stage / name, name)
        for name in ("tools/hardware.py", "tools/benchmark.py", "LICENSE", "docs/roadmap/M16.4.md"):
            out.write(name, Path(name).name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path)
    parser.add_argument("target", type=Path)
    parser.add_argument("--build", action="store_true")
    args = parser.parse_args()
    if args.build:
        build(args.stage)
    package(args.stage, args.target)
