"""Run with py -3 tests/m10_3_mouse_aim_options.py after mingw32-make windows."""
import re
import tempfile
from pathlib import Path
from m10_1_azarisz3d import ROOT, GAME, call


def main():
    source = (ROOT / GAME).read_text(encoding="utf-8")
    for label in ("OPTIONS", "Mouse Aiming", "Key Bindings", "Press a key...",
                  "Music Volume", "SFX Volume", "Quit Game?", "Yes", "No", "CRYPT KING"):
        assert label in source, label
    for literal in re.findall(r'"([^"]*)"', source):
        assert literal.isascii() and not re.search(r'\b(Zene|Hang|BE|KI)\b', literal), literal
    for folder in ("examples/engine2d", "demos/gdi"):
        for path in (ROOT / folder).rglob("*.sun"):
            assert "SetMouseCapture" not in path.read_text(encoding="utf-8"), path
    call("check", GAME)
    print("Azarisz3D check OK")
    (ROOT / ".tmp").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / ".tmp") as tmp:
        folder = Path(tmp).relative_to(ROOT)
        probe = folder / "Pointer.sun"
        (ROOT / probe).write_text("""module Pointer
use std.console.draw as D
pub proc Main in [] read [] edit [] fx [console.write] out I32
  do
    run free:Bool := (D.SetMouseCapture [false] [] [])
    run dx:I32 := (D.MouseDeltaX [] [] [])
    run dy:I32 := (D.MouseDeltaY [] [] [])
  give (if (and free (and (eq dx 0) (eq dy 0))) 0 1)
end
""", encoding="ascii")
        call("check", probe)
        call("--allow", "console.write", "run", probe)
        out = folder / "Options.slb"
        call("build", GAME, "-o", out)
        call("verify", out)
        result = call("exec", out, "OptionsTrial")
        assert result == b"0", result
    print("Pointer API, English UI, ESC, rebinding, volume, quit and 2D isolation OK")


if __name__ == "__main__":
    main()
