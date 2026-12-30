"""Build or run the offline M16.4 reference workload."""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

import benchmark as bench

TARGETS = {"2d": (60, 32), "3d": (30, 128)}
HERE = Path(__file__).resolve().parent
SCHEMA = "sunless-m16.4-v1"


def linux_info(system, root=Path("/sys/devices/system/cpu"), pci=Path("/sys/bus/pci/devices")):
    cores = set()
    for cpu in root.glob("cpu[0-9]*"):
        topo = cpu / "topology"
        if (topo / "core_id").is_file():
            cores.add(tuple((topo / key).read_text().strip()
                            for key in ("physical_package_id", "core_id")))
    adapters = []
    for dev in pci.iterdir():
        if (dev / "class").read_text().startswith("0x03"):
            ident = ":".join((dev / key).read_text().strip()[2:] for key in ("vendor", "device"))
            adapters.append("Intel UHD Graphics 600" if ident == "8086:3185" else ident)
    system.update(cores=len(cores), gpu=sorted(adapters))
    for line in Path("/etc/os-release").read_text().splitlines() if Path("/etc/os-release").exists() else []:
        if line.startswith("PRETTY_NAME="):
            system["distribution"] = line.split("=", 1)[1].strip('"')
    return system


def mismatch(system):
    checks = {
        "x64": (system.get("os"), system.get("arch")) in
               (("Windows", "AMD64"), ("Linux", "x86_64")),
        "Intel Celeron J4025": re.search(r"\bIntel\b.*\bCeleron\b.*\bJ4025\b",
                                         system.get("cpu", ""), re.I),
        "2 cores / 2 threads": system.get("cores") == system.get("threads") == 2,
        "UHD 600 only": len(system.get("gpu", [])) == 1 and
        re.fullmatch(r"Intel(?:\(R\))? UHD Graphics 600", system["gpu"][0].strip(), re.I),
    }
    return [label for label, ok in checks.items() if not ok]


def assess(system, results):
    checks = {}
    for scene, (fps, mib) in TARGETS.items():
        stats = results[scene]
        checks[scene] = dict(target_fps=fps, limit_mib=mib,
                             p95_ok=stats["frame_ns"]["p95"] * fps <= 10**9,
                             memory_ok=stats["peak_bytes"] < mib * 2**20)
    failed = mismatch(system)
    met = all(c["p95_ok"] and c["memory_ok"] for c in checks.values())
    status = "control" if failed else ("pass" if met else "fail")
    return dict(status=status, hardware_mismatch=failed, checks=checks)


def prepare(dest):
    if not bench.WIN:
        raise ValueError("Build on Windows x64")
    Path(".tmp").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=".tmp") as tmp:
        exe, module, config = bench.build(Path(".tmp") / Path(tmp).name)
        control = json.loads(Path("docs/benchmarks/m12.5-windows.json").read_bytes())
        config["expected"] = {s: control["series"][0]["full"][s]["frames"] for s in bench.SCENES}
        config["engine"] = bench.digest(exe.read_bytes())
        dest.mkdir(parents=True)
        for file in (exe, module, HERE / "benchmark.py", Path(__file__), Path("docs/roadmap/M16.4.md")):
            shutil.copyfile(file, dest / file.name)
        (dest / "build.json").write_text(json.dumps(config, indent=2), encoding="utf8")


WORKLOAD = dict(width=600, height=400, trials=6, warmup=60, frames=120,
                vm_iterations=256, lights="full", shadows="full", simd="auto",
                memory="peak working set (Windows) / max RSS (Linux)", timing="VM + CPU raster, no presentation")


def verify(report, config):
    """Check consistency, not authenticity, of a returned offline report."""
    if (report["schema"] != SCHEMA or report["build"] != config or
            report["workload"] != WORKLOAD or set(report["raw"]) != set(bench.SCENES)):
        raise ValueError("Incompatible workload or build")
    results = {}
    for scene, trials in report["raw"].items():
        if len(trials) != WORKLOAD["trials"]:
            raise ValueError("Incomplete series")
        for run in trials:
            samples = run["vm_native_ns"]
            if (run["frames"] != config["expected"][scene] or
                    len(samples) != WORKLOAD["frames"] or
                    any(len(pair) != 2 for pair in samples) or
                    any(type(v) is not int or v <= 0 for v in
                        [run["peak_bytes"], run["clock_hz"], *(v for pair in samples for v in pair)])):
                raise ValueError("Invalid trial")
        results[scene] = bench.summarize(trials, 60 if scene == "2d" else 30)
    if results != report["results"] or assess(report["system"], results) != report["assessment"]:
        raise ValueError("Inconsistent report")


def measure(folder):
    config = json.loads((folder / "build.json").read_bytes())
    engine = "engine.exe" if bench.WIN else "engine"
    command = [folder / engine]
    if not bench.WIN:
        command = [folder / "ld-musl-x86_64.so.1", "--library-path", folder, folder / engine]
    for name, key in ((engine, "engine"), ("Frame.slb", "bytecode")):
        if bench.digest((folder / name).read_bytes()) != config[key]:
            raise ValueError("Build mismatch: " + name)
    system = bench.system()
    if not bench.WIN:
        linux_info(system)
    print("CPU:", system["cpu"], "GPU:", system["gpu"], flush=True)
    raw = {s: [] for s in bench.SCENES}
    env = dict(bench.ENV, SUNLESS_LIGHTS="full", SUNLESS_SHADOWS="full", SUNLESS_RENDER_SCALE="100")
    for i in range(6):
        print(f"{i+1}/6", flush=True)
        k = i % 3
        for scene in bench.SCENES[k:] + bench.SCENES[:k]:
            output = subprocess.check_output([*command, "Frame.slb", scene, "full"],
                                             cwd=folder, env=env, timeout=180, text=True)
            run = bench.trial(output, 120)
            if run["frames"] != config["expected"][scene]:
                raise ValueError("M12.5 frame mismatch: " + scene)
            raw[scene].append(run)
    results = {s: bench.summarize(raw[s], 60 if s == "2d" else 30) for s in raw}
    return dict(schema=SCHEMA, utc=datetime.now(timezone.utc).isoformat(), system=system,
                build=config, workload=WORKLOAD,
                results=results, assessment=assess(system, results), raw=raw)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.verify:
        if args.output:
            parser.error("Verification does not write output")
        report = json.loads(args.verify.read_bytes())
        verify(report, json.loads((HERE / "build.json").read_bytes()))
        print("Consistent report:", report["assessment"])
        return 0
    if args.prepare:
        if args.output:
            parser.error("Choose preparation or measurement")
        prepare(args.prepare)
        return 0
    report = measure(HERE)
    path = args.output or Path("hardware-" + datetime.now().strftime("%Y%m%d-%H%M%S") + ".json")
    with path.open("x", encoding="utf8") as out:
        json.dump(report, out, separators=(",", ":"))
    print(path, report["assessment"])
    for scene, result in report["results"].items():
        print(scene, "p95 ms", result["frame_ns"]["p95"]/1e6,
              "peak MiB", round(result["peak_bytes"]/2**20, 2))
    print({"pass": "A referenciaértékek teljesültek.", "fail": "A célgép legalább egy határt túllépett.",
           "control": "Kontrollmérés más hardveren."}[report["assessment"]["status"]])
    return {"pass": 0, "fail": 1, "control": 2}[report["assessment"]["status"]]


if __name__ == "__main__":
    raise SystemExit(main())
