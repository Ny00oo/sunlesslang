"""Check the regression detector itself, including a one-channel change."""
from pathlib import Path
import copy
import json
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tools"))
import visual_regression as visual
from compare_render import compare


class VisualTests(unittest.TestCase):
    def test_round_trip(self):
        for path in visual.GOLDEN.glob("*.png"):
            rgb = visual.decode(path.read_bytes())
            self.assertEqual(visual.decode(visual.png(rgb)), rgb)
            self.assertIsNone(visual.difference(rgb, rgb)[1])

    def test_single_channel(self):
        rgb = bytes(visual.SIZE)
        changed = bytearray(rgb)
        changed[-1] = 1
        stats, mask = visual.difference(rgb, changed)
        self.assertEqual(stats, dict(changed=1, maximum=1, bounds=[599,399,599,399]))
        self.assertEqual(visual.decode(mask)[-3:], bytes([255,48,96]))

    def test_invalid_fixtures(self):
        rgb = bytes(visual.SIZE)
        encoded = visual.png(rgb)
        for bad in (b"", encoded[:-1], encoded+b"x", encoded[:22]+b"x"+encoded[23:]):
            with self.assertRaises(ValueError):
                visual.decode(bad)
        with self.assertRaises(ValueError):
            visual.difference(rgb, rgb[:-1])

    def test_profiles(self):
        data = json.loads(Path("docs/benchmarks/m12.5-windows.json").read_text())
        for series in data["series"]:
            compare(series)
            for mode, name in (("scalar","lit"), ("off25","2d"), ("sun50","3d")):
                bad = copy.deepcopy(series)
                bad[mode][name]["frames"] = "changed"
                with self.assertRaises(ValueError):
                    compare(bad)


if __name__ == "__main__":
    unittest.main()
