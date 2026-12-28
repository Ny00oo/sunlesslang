"""Interleave fixed raster profiles. No speed thresholds on shared CI hosts."""
import argparse
import json
import os
from pathlib import Path
import tempfile

import benchmark as b

PROFILES = {
    "full": (100, "full", "full", "auto"),
    "scalar": (100, "full", "full", "off"),
    "sun75": (75, "low", "sun", "auto"),
    "full50": (50, "full", "full", "auto"),
    "sun50": (50, "low", "sun", "auto"),
    "off25": (25, "off", "off", "auto"),
}


def compare(results):
    control = results["full"]
    for mode, scenes in results.items():
        for name, result in scenes.items():
            ref = control[name]
            if (mode == "scalar" or name == "2d") and result["frames"] != ref["frames"]:
                raise ValueError(f"{mode}/{name}: control image mismatch")
            result["delta_percent"] = {
                k: round(100*(v/ref["frame_ns"][k]-1), 2)
                for k, v in result["frame_ns"].items()
            }
    for name in ("3d", "lit"):
        a, c = (results[m][name]["frames"] for m in ("full50", "sun50"))
        if (a == c) != (name == "3d"):
            raise ValueError(f"{name}: unexpected shadow profile output")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=Path(".tmp/comparison"))
    parser.add_argument("--smoke", action="store_true")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    count, rounds = (6, 1) if args.smoke else (120, len(PROFILES))
    modes = list(PROFILES)
    raw = {m: {s: [] for s in b.SCENES} for m in modes}
    Path(".tmp").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=".tmp") as tmp:
        exe, module, config = b.build(Path(os.path.relpath(tmp)))
        for i in range(rounds):
            for scene in b.SCENES:
                for mode in modes[i:]+modes[:i]:
                    scale, lights, shadows, simd = PROFILES[mode]
                    b.ENV.update(SUNLESS_RENDER_SCALE=str(scale), SUNLESS_LIGHTS=lights,
                                 SUNLESS_SHADOWS=shadows, SUNLESS_SIMD=simd)
                    data = b.output(exe, module, scene, "smoke" if args.smoke else "full")
                    raw[mode][scene].append(b.trial(data, count, scale == 25 and scene != "2d"))
    results = {m: {s: b.summarize(runs, 60 if s == "2d" else 30)
                   for s, runs in scenes.items()} for m, scenes in raw.items()}
    compare(results)
    if not args.smoke:
        reference = json.loads(Path("docs/benchmarks/m12.5-windows.json").read_text())["series"][0]
        for mode, scenes in results.items():
            for scene, stats in scenes.items():
                if stats["frames"] != reference[mode][scene]["frames"]:
                    raise ValueError(f"{mode}/{scene}: frame sequence changed")
    report = dict(schema="sunless-comparison-v1", system=b.system(), build=config,
                  workload=dict(width=600, height=400, trials=rounds, frames=count,
                                warmup=count//2, period=60, vm_iterations=256,
                                order="rotate left one mode per round"),
                  profiles={k: dict(scale=v[0], lights=v[1], shadows=v[2], simd=v[3])
                            for k, v in PROFILES.items()}, results=results)
    for mode in modes:
        print(mode, *(results[mode][s]["frame_ns"]["p50"] for s in b.SCENES))
    for name, data in (("summary", report), ("samples", dict(report, raw=raw))):
        (args.output/(name+".json")).write_bytes((json.dumps(data, indent=2)+"\n").encode())


if __name__ == "__main__":
    main()
