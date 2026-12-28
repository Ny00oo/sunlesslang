"""M12.0 CPU frame benchmark. Run from the repository root."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import statistics
import subprocess
import tempfile

WIN = os.name == "nt"
SCENES = ("2d", "3d", "lit")
FLAGS = "-std=c17 -Wall -Wextra -Wpedantic -Werror -ffp-contract=off -Icompiler -Iruntime -Itools/project -O2 -DVM_ONLY".split()
ENV = {k: v for k, v in os.environ.items() if not k.startswith("SUNLESS_")}


def output(*args):
    return subprocess.check_output(args, env=ENV, text=True, encoding="utf8").strip()


def system():
    info = dict(os=platform.system(), version=platform.release(), arch=platform.machine(),
                threads=os.cpu_count(), renderer="software")
    if WIN:
        data = output("powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
                      "$ErrorActionPreference='Stop'; $p=Get-CimInstance Win32_Processor;"
                      "@{cpu=$p.Name; cores=$p.NumberOfCores;"
                      "ram_bytes=(Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory;"
                      "gpu=@((Get-CimInstance Win32_VideoController).Name)}|ConvertTo-Json -Compress")
        info.update(json.loads(data))
        info["version"] = platform.version()
    else:
        cpu = Path("/proc/cpuinfo").read_text().splitlines()
        info["cpu"] = next((s.split(':', 1)[1].strip() for s in cpu if s.startswith('model name')),
                           platform.machine())
        info["ram_bytes"] = int(Path("/proc/meminfo").read_text().split()[1])*1024
    return info


def digest(data):
    return hashlib.sha256(data).hexdigest()


def build(folder):
    flags = FLAGS.copy()
    libs = ["-lcrypto", "-lm"]
    if WIN:
        flags += "-D_WIN32_WINNT=0x0602 -D__USE_MINGW_ANSI_STDIO=1 -DSUNLESS_CONSOLE_ONLY -static-libgcc -municode".split()
        libs = "-lntdll -lbcrypt -lm -luser32 -lpsapi".split()
    sources = ["compiler/shared.c", *sorted(map(str, Path("runtime").glob("*.c"))),
               "benchmarks/engine.c"]
    exe = folder / ("engine.exe" if WIN else "engine")
    module = folder / "Frame.slb"
    compiler = "sunless.exe" if WIN else "sunless"
    output(str(Path(compiler).resolve()), "build", "benchmarks/Frame.sun",
           *(["-o"] if WIN else []), module)
    output("gcc", *flags, *sources, "-o", exe, *libs)
    return exe, module, dict(gcc=output("gcc", "-dumpfullversion"),
                             target=output("gcc", "-dumpmachine"), flags=flags+libs,
                             harness=digest(Path("benchmarks/engine.c").read_text().encode()),
                             bytecode=digest(module.read_bytes()))


def trial(data, count, quarter_3d=False):
    header, *rows = data.splitlines()
    hz, peak = map(int, header.split())
    if len(rows) != count or min(hz, peak) <= 0:
        raise ValueError("invalid trial size, clock or memory")
    samples, hashes = [], []
    for row in rows:
        a, b, image = row.split()
        sample = [round(int(x)*1_000_000_000/hz) for x in (a, b)]
        if min(sample) <= 0:
            raise ValueError("invalid duration")
        samples.append(sample)
        hashes.append(image)
    # At 150x100 the fixed camera sees the same pixel coverage at phases
    # 24 and 25. Lighting can still distinguish these two frames.
    cycle = hashes[:60]
    if quarter_3d and len(cycle) > 25 and cycle[24] == cycle[25]:
        cycle.pop(25)
    if len(set(cycle)) != len(cycle) or hashes[60:] != hashes[:max(0, count-60)]:
        raise ValueError("static or inconsistent frame sequence")
    return dict(peak_bytes=peak, clock_hz=hz, vm_native_ns=samples,
                frames=digest("".join(hashes).encode()))


def distribution(values):
    seq = sorted(values)
    return {"p%d" % p: seq[math.ceil(len(seq)*p/100)-1] for p in (50, 95, 99)}


def summarize(runs, fps):
    if len({r["frames"] for r in runs}) != 1:
        raise ValueError("different output across trials")
    samples = [pair for r in runs for pair in r["vm_native_ns"]]
    total = [sum(pair) for pair in samples]
    return dict(samples=len(total), frame_ns=distribution(total),
                vm_ns=distribution([a for a, _ in samples]),
                native_ns=distribution([b for _, b in samples]),
                mean_ns=round(statistics.mean(total)), maximum_ns=max(total),
                budget_fps=fps, over_budget=sum(t*fps > 10**9 for t in total),
                peak_bytes=max(r["peak_bytes"] for r in runs),
                trial_peak_bytes=[r["peak_bytes"] for r in runs],
                trial_p50_ns=[distribution(list(map(sum, r["vm_native_ns"])))["p50"] for r in runs],
                frames=runs[0]["frames"])


def compare(old, new):
    for key in ("schema", "system", "build", "workload"):
        if old[key] != new[key]:
            raise ValueError("incompatible " + key)
    for name in SCENES:
        a, b = old["results"][name], new["results"][name]
        if a["frames"] != b["frames"]:
            raise ValueError("image mismatch: " + name)
        print(name, "peak bytes", "%+d" % (b["peak_bytes"]-a["peak_bytes"]))
        for metric in ("p50", "p95", "p99"):
            print(name, metric, "%+.2f%%" % (100*(b["frame_ns"][metric]/a["frame_ns"][metric]-1)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--smoke", action="store_true")
    parser.add_argument("--compare", type=Path)
    parser.add_argument("--output", type=Path, default=Path(".tmp/benchmark.json"))
    parser.add_argument("--raw", type=Path)
    parser.add_argument("--render-scale", type=int, choices=(25, 50, 75, 100), default=100)
    parser.add_argument("--lights", choices=("off", "low", "full"), default="full")
    parser.add_argument("--shadows", choices=("off", "sun", "full"), default="full")
    parser.add_argument("--scalar", action="store_true", help="disable raster SIMD")
    args = parser.parse_args()
    paths = [p.resolve() for p in (args.output, args.raw, args.compare) if p]
    if len(set(paths)) != len(paths):
        parser.error("use distinct report, raw and comparison paths")
    count, repeats = (6, 2) if args.smoke else (120, 5)
    workload = dict(width=600, height=400, warmup=count//2, frames=count,
                    trials=repeats, period=60, vm_iterations=256,
                    scenes={"2d": "96 circles, lines and alpha sprites each",
                            "3d": "48 quads and textured floor",
                            "lit": "3d with 2 point lights and shadows"})
    # Preserve the M12.0 control report and isolate trials from caller settings.
    if (args.render_scale, args.lights, args.shadows) != (100, "full", "full"):
        workload["profile"] = dict(scale=args.render_scale, lights=args.lights,
                                   shadows=args.shadows, width=6*args.render_scale,
                                   height=4*args.render_scale)
    ENV.update(SUNLESS_RENDER_SCALE=str(args.render_scale), SUNLESS_LIGHTS=args.lights,
               SUNLESS_SHADOWS=args.shadows)
    if args.scalar:
        ENV["SUNLESS_SIMD"]="off"
        workload["simd"]="off"
    raw = {name: [] for name in SCENES}
    Path(".tmp").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=".tmp") as tmp:
        exe, module, config = build(Path(os.path.relpath(tmp)))
        for i in range(repeats):
            k = i % len(SCENES)
            for name in SCENES[k:]+SCENES[:k]:
                data = output(exe, module, name, "smoke" if args.smoke else "full")
                raw[name].append(trial(data, count, args.render_scale == 25 and name != "2d"))
    results = {s: summarize(raw[s], 60 if s == "2d" else 30) for s in SCENES}
    if len({r["frames"] for r in results.values()}) != len(SCENES):
        raise ValueError("identical scenes")
    report = dict(schema="sunless-m12.0-v1", system=system(), build=config,
                  workload=workload, results=results)
    if args.compare:
        compare(json.loads(args.compare.read_text()), report)
    for name, result in results.items():
        print(name, result["frame_ns"], "peak bytes", result["peak_bytes"])
    for path, obj in ((args.raw, dict(report, raw=raw)), (args.output, report)):
        if path:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes((json.dumps(obj, indent=2)+"\n").encode())


if __name__ == "__main__":
    main()
