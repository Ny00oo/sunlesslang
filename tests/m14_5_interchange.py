"""Host conversion, malformed inputs and a real installed SLB4 round trip."""
import io
import os
from pathlib import Path
import struct
import subprocess as sp
import sys
import tempfile
import unittest
import wave
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import interchange as x
import lifecycle
import sunapp as pkg

SHIP = ROOT / "examples/engine2d/data/ship.slas"
BELL = ROOT / "examples/engine2d/audio/bell.wav"


def png(data, w=1, h=1, color=6, extra=b""):
    header = struct.pack(">IIBBBBB", w, h, 8, color, 0, 0, 0)
    return (x.PNG + x.chunk(b"IHDR", header) + extra + x.chunk(b"IDAT", zlib.compress(data))
            + x.chunk(b"IEND", b""))


class Formats(unittest.TestCase):
    def test_text(self):
        text = "Árvíztűrő tükörfúrógép 😃\r\n"
        for encoding in ("utf-8-sig", "utf-16", "utf-8"):
            self.assertEqual(x.transform(text.encode(encoding), ".txt", ".txt"), text.encode())
        for data in (b"\x80", b"x\x00", b"\x1b[0m", b"a"*(x.MAX_TEXT+1)):
            self.assertRaises(ValueError, x.transform, data, ".txt", ".txt")

    def test_json(self):
        raw = b'{"value":[1.0000123456789012345,true,null]}'
        self.assertEqual(x.transform(raw, ".json", ".json"), raw)
        for data in (b'{"x":0,"x":1}', b'NaN', b'1e9999', b'"\\ud800"', b'['*49+b']'*49,
                     b'{"a":1} extra', b'["x",]'):
            self.assertRaises(ValueError, x.transform, data, ".json", ".json")

    def test_csv(self):
        self.assertEqual(x.table('a,b\n"x,y",-12\n'), b'a,b\r\n"x,y",-12\r\n')
        for s in ('a,b\nc', '"x', 'a, =1', 'a,@SUM(A1)', 'a,+CMD', 'a,\tfoo', 'a,-X'):
            self.assertRaises(ValueError, x.table, s)

    def test_rgba(self):
        raw = SHIP.read_bytes()
        new = x.transform(x.transform(raw, ".slas", ".png"), ".png", ".slas")
        self.assertEqual(x.slas(new), x.slas(raw))
        self.assertRaises(ValueError, x.slas, raw[:-1])

    def test_filters(self):
        for mode in range(5):
            # Two identical rows of two identical RGBA pixels.
            a = bytes([20, 40, 60, 80])
            b = bytes(4)
            first = a + (a, b, a, bytes(v//2 for v in a), b)[mode]
            second = (a, a, b, bytes(v//2 for v in a), b)[mode] + (a if mode == 0 else b)
            encoded = bytes([mode])+first+bytes([mode])+second
            self.assertEqual(x.slas(x.png_read(png(encoded, 2, 2)))[2], a*4)

    def test_palette(self):
        extra = x.chunk(b"PLTE", b"\x10\x20\x30") + x.chunk(b"tRNS", b"\x40")
        self.assertEqual(x.png_read(png(bytes(2), color=3, extra=extra))[28:], b"\x10\x20\x30\x40")
        self.assertRaises(ValueError, x.png_read, png(b"\0\1", color=3, extra=extra))
        self.assertEqual(x.png_read(png(b"\0\x23", color=0))[28:], b"\x23\x23\x23\xff")

    def test_bad_png(self):
        p = png(bytes(5))
        for bad in (p[:-1], p+b"x", p[:17]+b"x"+p[18:], png(bytes(5), 5000),
                    png(bytes(1048576)), png(bytes(4)), png(b"\5"+bytes(4)),
                    png(bytes(5), extra=x.chunk(b"ABCD", b""))):
            self.assertRaises(ValueError, x.png_read, bad)

    def test_pcm(self):
        raw = BELL.read_bytes()
        aiff = x.transform(raw, ".wav", ".aiff")
        back = x.transform(aiff, ".aiff", ".wav")
        with wave.open(io.BytesIO(raw)) as a, wave.open(io.BytesIO(back)) as b:
            self.assertEqual(a.getparams(), b.getparams())
            self.assertEqual(a.readframes(a.getnframes()), b.readframes(b.getnframes()))

    def test_bad_audio(self):
        raw = x.transform(BELL.read_bytes(), ".wav", ".wav")
        for bad in (raw[:-1], raw[:20]+b"\3"+raw[21:], raw[:24]+bytes(4)+raw[28:]):
            self.assertRaises(ValueError, x.transform, bad, ".wav", ".wav")
        aiff = x.transform(raw, ".wav", ".aif")
        self.assertRaises(ValueError, x.transform, aiff[:-2], ".aif", ".wav")

    def test_types(self):
        for kind in (".exe", ".slb", ".sun", ".zip", ".html"):
            self.assertRaises(ValueError, x.transform, b"text", ".txt", kind)
        self.assertRaises(ValueError, x.transform, b"{}", ".json", ".png")


class Exchange(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        docs = ROOT / "docs/roadmap"
        cls.package = pkg.build(docs / "exchange.json", docs / "Exchange.sun")

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.home = self.root / "registry"
        self.path = self.root / "app.sunapp"
        self.path.write_bytes(self.package)
        self.call("install", self.path)

    def call(self, cmd, *args, ok=True):
        result = sp.run([sys.executable, ROOT / "tools/sunapp.py", cmd, "--home", self.home,
                         *args], cwd=self.root, capture_output=True, timeout=90)
        self.assertEqual(result.returncode == 0, ok, (cmd, result.stderr))
        self.assertNotIn(b"Traceback", result.stderr)

    def test_installed(self):
        for i, (ext, data) in enumerate([(".txt", "Ősz".encode()), (".png", png(b"\0\1\2\3\4")),
                                         (".wav", BELL.read_bytes()), (".json", b'{"x":2}')]):
            src = self.root / ("src"+ext)
            src.write_bytes(data)
            self.call("import", "exchange", "save:0", src, *(["--replace"] if i else []))
            self.call("launch", "exchange", "--grant", "fs.read", "--grant", "fs.write")
            out = self.root / ("out"+ext)
            self.call("export", "exchange", "save:1", out)
            self.assertEqual(out.read_bytes(), x.transform(data, ext, ext))

    def test_no_loss(self):
        src = self.root / "input.txt"
        src.write_bytes(b"first")
        self.call("import", "exchange", "save:2", src)
        src.write_bytes(b"second")
        self.call("import", "exchange", "save:2", src, ok=False)
        self.call("export", "exchange", "save:2", src, ok=False)
        self.assertEqual(src.read_bytes(), b"second")
        src.write_bytes(b"\xff")
        self.call("import", "exchange", "save:2", src, "--replace", ok=False)
        self.call("export", "exchange", "save:2", "out.txt")
        self.assertEqual((self.root / "out.txt").read_bytes(), b"first")
        self.call("export", "exchange", "save:2", "bad.png", ok=False)
        self.assertFalse((self.root / "bad.png").exists())

    def test_busy_and_paths(self):
        src = self.root / "input.txt"
        src.write_bytes(b"hello")
        with lifecycle.lock(self.home / "app-exchange/app.lock") as locked:
            self.assertTrue(locked)
            self.call("import", "exchange", "save:0", src, ok=False)
        self.call("import", "exchange", "save:4", src, ok=False)
        self.call("import", "exchange", "save:0", "../input.txt", ok=False)
        self.call("import", "exchange", "save:0", self.path, ok=False)
        if os.name != "nt":
            link = self.root / "alias.txt"
            link.symlink_to(src)
            self.call("import", "exchange", "save:0", link, ok=False)

    def test_quota(self):
        src = self.root / "large.png"
        src.write_bytes(png(bytes(1024*(1+4096)), 1024, 1024))
        self.call("import", "exchange", "save:0", src)
        self.call("import", "exchange", "save:1", src, ok=False)
        self.call("export", "exchange", "save:0", "retained.slas")
        self.assertEqual((self.root / "retained.slas").stat().st_size, 4194304 + 28)

    def test_permissions(self):
        cfg = pkg.decode((ROOT / "docs/roadmap/exchange.json").read_bytes())
        cfg.update(id="console", permissions=["console.write"])
        config = self.root / "console.json"
        config.write_bytes(pkg.encode(cfg))
        self.path.write_bytes(pkg.build(config, ROOT / "examples/hello/src/App.sun"))
        self.call("install", self.path)
        self.call("import", "console", "save:0", config, ok=False)
        self.call("export", "console", "save:0", "bad.json", ok=False)
        self.assertFalse((self.root / "bad.json").exists())

    def test_pipe(self):
        saves = self.root / "saves"
        saves.mkdir()
        args = [pkg.VM, "--save-root", saves, "--save-app", "probe"]
        for bad in (b"x", b"xxx"):
            self.assertNotEqual(sp.run(args+["slot-create", "save:0", "2"], cwd=self.root,
                                       input=bad, capture_output=True).returncode, 0)
        data = bytes(range(256))
        sp.run(args+["slot-create", "save:0", "256"], cwd=self.root, input=data, check=True)
        self.assertEqual(sp.check_output(args+["slot-get", "save:0"], cwd=self.root), data)


if __name__ == "__main__":
    unittest.main()
