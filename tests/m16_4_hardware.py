"""Reference checks use synthetic boundary cases, never CI machine speed."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import hardware as hw

DEVICE = dict(os="Windows", arch="AMD64", cpu="Intel(R) Celeron(R) J4025 CPU @ 2.00GHz",
              cores=2, threads=2, gpu=["Intel(R) UHD Graphics 600"])


class Hardware(unittest.TestCase):

    def setUp(self):
        win = patch.object(hw.bench, "WIN", True)
        win.start()
        self.addCleanup(win.stop)
        self.data = {name: dict(frame_ns={"p95": 10**9 // fps}, peak_bytes=mib * 2**20 - 1)
                     for name, (fps, mib) in hw.TARGETS.items()}

    def test_exact_device(self):
        self.assertEqual(hw.assess(DEVICE, self.data)["status"], "pass")
        for override in (dict(cpu="Intel Celeron J4005"), dict(cpu="Intel Celeron J40250"), dict(threads=4), dict(cores=4),
                         dict(gpu=[]), dict(gpu=DEVICE["gpu"] + ["Discrete"]),
                         dict(gpu=["Intel UHD Graphics 6000"]), dict(os="Linux"), dict(arch="ARM64")):
            self.assertEqual(hw.assess({**DEVICE, **override}, self.data)["status"], "control")

    def test_zorin(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for i in range(2):
                topo = root / f"cpu{i}" / "topology"
                topo.mkdir(parents=True)
                (topo / "physical_package_id").write_text("0")
                (topo / "core_id").write_text(str(i))
            gpu = root / "pci" / "card"
            gpu.mkdir(parents=True)
            for key, value in dict(vendor="0x8086", device="0x3185", **{"class": "0x030000"}).items():
                (gpu / key).write_text(value)
            info = hw.linux_info(dict(DEVICE, os="Linux", arch="x86_64"), root, gpu.parent)
            self.assertEqual(hw.mismatch(info), [])
            (gpu / "device").write_text("0x3184")
            self.assertTrue(hw.mismatch(hw.linux_info(info, root, gpu.parent)))

    def test_published_profiles(self):
        folder = Path(__file__).resolve().parents[1] / "docs/benchmarks"
        for name, status in (("zorin-j4025", "pass"), ("control", "control")):
            data = json.loads((folder / f"m16.4-{name}.json").read_bytes())
            self.assertEqual(hw.assess(data["system"], data["results"]), data["assessment"])
            self.assertEqual(data["assessment"]["status"], status)
            for scene in hw.bench.SCENES:
                self.assertEqual(data["results"][scene]["samples"], 720)

    def test_limits(self):
        for result in self.data.values():
            for obj, key in ((result, "peak_bytes"), (result["frame_ns"], "p95")):
                obj[key] += 1
                self.assertEqual(hw.assess(DEVICE, self.data)["status"], "fail")
                obj[key] -= 1

    def test_integrity(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder / "engine.exe").write_bytes(b"damaged")
            (folder / "build.json").write_text('{"engine":"bad"}')
            with self.assertRaisesRegex(ValueError, "Build mismatch"):
                hw.measure(folder)

    @patch.object(hw.bench, "system", return_value=DEVICE)
    @patch.object(hw.subprocess, "check_output")
    def test_measure(self, call, system):
        def fake(args, **kw):
            scene = hw.bench.SCENES.index(args[2])
            return "1000000000 4096\n" + "".join(
                f"100 200 {scene*60+i%60:08x}\n" for i in range(120))
        call.side_effect = fake
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            for name in ("engine.exe", "Frame.slb"):
                (folder / name).write_bytes(b"test")
            h = hw.bench.digest(b"test")
            hashes = {s: hw.bench.trial(fake([0, 0, s]), 120)["frames"] for s in hw.bench.SCENES}
            meta = folder / "build.json"
            meta.write_text(json.dumps(dict(engine=h, bytecode=h, expected=hashes)))
            report = hw.measure(folder)
            self.assertEqual(call.call_count, 18)
            self.assertEqual(report["results"]["lit"]["samples"], 720)
            self.assertEqual(report["assessment"]["status"], "pass")
            config = json.loads(meta.read_bytes())
            hw.verify(report, config)
            report["assessment"]["status"] = "control"
            with self.assertRaisesRegex(ValueError, "Inconsistent"):
                hw.verify(report, config)
            report["raw"]["3d"].pop()
            with self.assertRaisesRegex(ValueError, "Incomplete"):
                hw.verify(report, config)
            hashes["2d"] = "bad"
            meta.write_text(json.dumps(dict(engine=h, bytecode=h, expected=hashes)))
            with self.assertRaisesRegex(ValueError, "frame mismatch"):
                hw.measure(folder)


if __name__ == "__main__":
    unittest.main()
