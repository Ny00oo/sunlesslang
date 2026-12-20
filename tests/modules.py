"""M4.1 multi-file compiler and linked VM regression tests."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
import jsonschema

exe = Path(os.getenv("SUNLESS", "./sunless")).resolve()
sample = Path("examples/project/Game.sun").resolve()
args = ["Step", "0.5", "10,20,30", "4,-2,6"]
schema = json.loads(Path("spec/diagnostics/report.schema.json").read_text())


def op(body, name="Main"):
    return f"pub op {name} in [] read [] edit [] fx [] out I32 give {body} end\n"


class Modules(unittest.TestCase):
    def test_module_limit(self):
        for i in range(128):
            self.write(f"M{i}", op("1"))
        self.error("SL-V001", "".join(f"use M{i} as A{i}\n" for i in range(128)))

    def test_size_limit(self):
        self.write("Lib", "#" * 1048576)
        self.error("SL-V001", "use Lib as L")

    def test_api_schema(self):
        info = json.loads(self.cli("describe", sample, "Step"))
        info["contract"] = json.loads(Path("spec/api/rules.json").read_text())["proc"]
        jsonschema.validate(info, json.loads(Path("spec/api/index.schema.json").read_text()))

    def test_variant(self):
        self.write("Lib", "pub variant Hit [Miss [] Found [x:I32]] end")
        self.write("Game", """use Lib as L
pub op Main in [] read [] edit [] fx [] out I32
  let h:L.Hit := (tag L.Hit Found 17)
  give (match h [Miss [] 0] [Found [n] n])
end""")
        self.cli("build", self.main, "variant.slb")
        self.assertEqual(self.cli("exec", "variant.slb", "Main").strip(), "17")

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.main = self.root / "Game.sun"

    def cli(self, *cmd, rc=0):
        p = subprocess.run([exe, *cmd], cwd=self.root, text=True,
                           capture_output=True, timeout=8)
        self.assertEqual(p.returncode, rc, (p.stdout, p.stderr))
        self.assertNotIn("Sanitizer", p.stderr)
        self.assertNotIn("runtime error:", p.stderr)
        return p.stdout

    def write(self, name, body):
        path = self.root / (name.replace(".", "/") + ".sun")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(f"module {name}\n{body}")
        return path

    def error(self, code, body):
        self.write("Game", body)
        doc = json.loads(self.cli("check4", "--json", self.main, rc=1))
        jsonschema.validate(doc, schema)
        self.assertEqual(doc["profile"], "M4.1")
        d = doc["diagnostics"][0]
        self.assertEqual(d["code"], code, doc)
        return d

    def test_graph(self):
        graph = json.loads(self.cli("graph", sample))
        jsonschema.validate(graph, json.loads(Path("spec/api/graph.schema.json").read_text()))
        self.assertEqual([m["name"] for m in graph["modules"]],
                         ["Engine.Types", "Engine.Math", "Engine.Physics", "Game"])
        self.assertEqual(graph["modules"][-1]["imports"][0]["alias"], "T")
        check = json.loads(self.cli("check4", "--json", sample))
        jsonschema.validate(check, schema)
        self.assertEqual(graph["snapshotId"], check["snapshotId"])

    def test_standalone(self):
        direct = self.cli("run", sample, *args)
        self.assertEqual(json.loads(direct), dict(x=12, y=19, z=33))
        self.cli("build", sample, "game.slb")
        self.assertEqual(self.cli("verify", "game.slb").strip(), "OK SLB2")
        self.assertEqual(self.cli("exec", "game.slb", *args), direct)
        self.cli("exec", "game.slb", "Engine.Math.Scale", "1", "2", rc=2)

    def test_context(self):
        info = json.loads(self.cli("describe", sample, "Engine.Physics.Integrate"))
        self.assertEqual(info["module"], "Engine.Physics")
        self.assertEqual(info["calls"], ["Engine.Math.Advance"])
        self.assertIn("Engine.Types.Position", info["layouts"])
        self.cli("describe", sample, "Engine.Math.Scale", rc=1)

    def test_root(self):
        path = sample.parent / "Engine/Physics.sun"
        self.cli("--root", sample.parent, "check4", path)
        self.cli("check4", path, rc=1)

    def test_hash(self):
        self.write("Game", "use Lib as L\n"+op("(L.F)"))
        self.write("Lib", op("1", "F"))
        first = self.cli("graph", self.main)
        copy = self.root/"copy"
        copy.mkdir()
        for f in self.root.glob("*.sun"):
            shutil.copy(f, copy)
        self.assertEqual(first, self.cli("graph", copy/"Game.sun"))
        self.write("Lib", op("2", "F"))
        self.assertNotEqual(first, self.cli("graph", self.main))

    def test_missing(self):
        d = self.error("SL-I001", "use Absent as A")
        self.assertEqual(d["expected"], "Absent.sun")

    def test_mismatch(self):
        (self.root/"Lib.sun").write_text("module Extra")
        d = self.error("SL-I002", "use Lib as L")
        self.assertEqual(d["span"]["source"], "Lib.sun")

    def test_cycle(self):
        self.write("Lib", "use Sub as S\n"+op("1"))
        self.write("Sub", "use Lib as L")
        d = self.error("SL-I003", "use Lib as L")
        self.assertIn("Lib -> Sub -> Lib", d["message"])

    def test_duplicate(self):
        self.write("Lib", "")
        self.error("SL-I004", "use Lib as L use Lib as L")

    def test_transitive(self):
        self.write("Lib", "use Sub as S\n"+op("1"))
        self.write("Sub", op("1", "F"))
        self.error("SL-I005", "use Lib as L\n"+op("(S.F)"))

    def test_private(self):
        lib = self.write("Engine.Lib", op("42", "Hidden")[4:])
        d = self.error("SL-I006", "use Engine.Lib as L\n"+op("(L.Hidden)"))
        for key, path in [("span", self.main), ("related", lib)]:
            s = d[key]
            self.assertEqual(s["source"], path.relative_to(self.root).as_posix())
            self.assertEqual(path.read_bytes()[s["start"]:s["end"]], b"Hidden")
            self.assertEqual(s["line"], 3 if key == "span" else 2)

    def test_hidden_type(self):
        self.write("Lib", "record Hidden [i:I32] end")
        self.error("SL-I006", "use Lib as L\nrecord X [i:L.Hidden] end")

    def test_case(self):
        self.write("Lib", "")
        self.error("SL-I007", "use Lib as L use lib as X")

    def test_reserved(self):
        self.error("SL-I008", "use std.net as Net")

    def test_leak(self):
        self.error("SL-I009", "record Hidden [i:I32] end\n"
                   "pub record Box [item:Option<Hidden>] end")

    def test_namespaces(self):
        for name, value in [("One", "1"), ("Two", "2")]:
            self.write(name, op(value, "F"))
        self.write("Game", "use One as A use Two as B\n"+op("(add (A.F) (B.F))"))
        self.cli("build", self.main, "pair.slb")
        self.assertEqual(self.cli("exec", "pair.slb", "Main").strip(), "3")
        self.error("SL-N001", "use One as A\n"+op("(F)"))

    def test_nominal(self):
        for name in ["One", "Two"]:
            self.write(name, "pub record P [x:I32] end")
        self.error("SL-T001", "use One as A use Two as B\n"
                   "op F in [p:A.P] read [] edit [] fx [] out B.P give p end")

    def test_symlink(self):
        (self.root/"real").write_text("module Lib")
        (self.root/"Lib.sun").symlink_to("real")
        self.error("SL-I001", "use Lib as L")

    def test_dependency_lexer(self):
        self.write("Lib", "@")
        d = self.error("SL-L001", "use Lib as L")
        self.assertEqual(d["span"]["start"], len("module Lib\n"))
        self.assertEqual(d["span"]["source"], "Lib.sun")


if __name__ == "__main__":
    unittest.main()
