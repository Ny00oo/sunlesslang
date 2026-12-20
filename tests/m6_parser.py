"""M6.2 differential tests. Run from the project root."""
import json
import os
from pathlib import Path
import random
import tempfile
import unittest

from m6_lexer import VM, ROOT, LIMIT, TMP, call, digest
from parser_probe import build

SEED = 6202026
DRIVER = ROOT / "compiler_sun/ParseDriver.sun"
HEADER = "module Case\npub op F in [x:I32] read [] edit [] fx [] out I32 give "


def generated():
    rand = random.Random(SEED)
    for i in range(1000):
        expr = str(i)
        for _ in range(rand.randrange(1, 8)):
            expr = rand.choice(["(add x {})", "(if true {} x)", "(mul {} 2)", "(sub {} x)"]).format(expr)
        source = HEADER + expr + " end"
        mode = rand.randrange(5)
        if mode == 0:
            source = source[:-5] + " end"
        if mode == 1:
            source = source[:-4]
        if mode == 2:
            source = source.replace("] read", " read")
        yield source.encode(), mode < 3


def encode(tree):
    lines = []
    for t in tree["tokens"]:
        lines.append("T {code} {startByte} {endByte}\n".format(**t))
    for n in tree["nodes"]:
        lines.append("N {kind} {base} {first} {limit}\n".format(**n))
    return "".join(lines).encode()


def engine_sources():
    import re
    files = {}
    def visit(name):
        if name in files:
            return
        files[name] = (ROOT / "examples/engine/src" / (name+".sun")).read_bytes()
        for target in re.findall(rb"^use (\w+) as ", files[name], re.MULTILINE):
            visit(target.decode())
    visit("App")
    return files


class Parser(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        TMP.mkdir(exist_ok=True)
        tmp = tempfile.TemporaryDirectory(dir=TMP)
        cls.addClassCleanup(tmp.cleanup)
        cls.work = Path(tmp.name)
        cls.san = VM.name.endswith("-san")
        cls.ref = build(cls.work, cls.san)
        cls.vm_dir = cls.work / "vm"
        cls.c_dir = cls.work / "c"
        cls.vm_dir.mkdir()
        cls.c_dir.mkdir()
        cls.mod = cls.work / "parser.slb"
        call(VM, "build", DRIVER, cls.mod)
        if call(VM, "verify", cls.mod).stdout.strip() != b"OK SLB4":
            raise AssertionError("Expected SLB4")
        cls.rows = []
        cls.report = TMP / ("m6-parser-san.json" if cls.san else "m6-parser.json")
        cls.report.unlink(missing_ok=True)

    @classmethod
    def tearDownClass(cls):
        files = ["compiler/parser.c", "compiler/modules.c", "tests/parser_reference.c",
                 "tests/parser_probe.py", "tests/m6_parser.py"]
        doc = dict(seed=SEED, version=call(VM,"--version").stdout.decode().split()[1],
                   binary=digest(cls.mod.read_bytes()), files={f:digest(Path(f).read_bytes()) for f in files},
                   cases=cls.rows)
        cls.report.write_text(json.dumps(doc, indent=2)+"\n")

    def parse(self, raw, strict=False, entry="Parse"):
        (self.vm_dir / "input").write_bytes(raw)
        out = call(VM, "--steps", LIMIT, "--allow-read", self.vm_dir, "exec", self.mod,
                   entry, "input", str(strict).lower()).stdout
        result = json.loads(out)
        self.assertEqual(result["tag"], "Ok")
        return result["values"][0]

    def compare(self, name, raw, error=None, path=None, root=""):
        if path is None:
            path = self.c_dir / "Case.sun"
            path.write_bytes(raw)
        self.assertEqual(path.read_bytes(), raw)
        ref = call(self.ref, path, root).stdout
        result = self.parse(raw)
        data = result["values"][0]
        if error:
            self.assertEqual(result["tag"], "Failed", name)
            self.assertEqual(data["code"], error, name)
            _, code, a, b, x, y, expected = ref.decode().split()
            # C omits some related locations and expectations. Compare all
            # emitted fields, and assert the richer diagnostics separately.
            opener = (data["openStart"], data["openEnd"]) if x != "-1" else (-1, -1)
            want = data["expected"] if expected != "-" else "-"
            actual = ("E {} {} {} {} {} {}\n".format(data["code"], data["startByte"],
                      data["endByte"], *opener, want)).encode()
        else:
            self.assertEqual(result["tag"], "Parsed", (name, data.get("code")))
            actual = encode(data)
        if actual != ref:
            folder = TMP / "parser-mismatch"
            folder.mkdir(exist_ok=True)
            for key, blob in [("source.sun",raw),("c.txt",ref),("sunless.txt",actual)]:
                (folder/key).write_bytes(blob)
            i = next((i for i,(a,b) in enumerate(zip(ref,actual)) if a!=b),min(len(ref),len(actual)))
            self.fail((name,i,ref[i:i+80],actual[i:i+80]))
        self.rows.append(dict(name=name,input=digest(raw),reference=digest(ref),sunless=digest(actual),
                              error=error,nodes=len(data.get("nodes",[]))))
        return data

    def test_corpus(self):
        for folder in ["examples", "compiler_sun", "tests"]:
            for path in sorted(Path(folder).rglob("*.sun")):
                root = "examples/project" if path.parent == Path("examples/project/Engine") else ""
                self.compare(str(path), path.read_bytes(), path=path, root=root)

    def test_generated(self):
        seen = set()
        for i,(raw,bad) in enumerate(generated()):
            seen.add(raw)
            self.compare(f"generated/{i}", raw, "SL-P001" if bad else None)
        self.assertEqual(len(seen), 1000)

    def test_delimiters(self):
        for i,(s,opening,want) in enumerate([
            (HEADER+"(add x (mul x 2] end","(",")"),
            (HEADER+"(add x 1","(",")"),
            (HEADER.replace("] read"," read")+"x end","[","]"),
            (HEADER+"x","F","end"),
            ("module Case record R [x:List<I32] end","<",">"),
            ("module Case record R [x:I32","[","]"),
            ("module Case proc P in [] read [] edit [] fx [] out Unit do when true do give unit end","when","end"),
            ('module Case op F in [] read [] edit [] fx [] out Text give (if true "ő" "😀" end',"(",")"),
        ]):
            raw = s.encode()
            d = self.compare(f"closer/{i}", raw, "SL-P001")
            a = raw.rindex(opening.encode(),0,d["startByte"])
            self.assertEqual((d["openStart"],d["openEnd"],d["expected"]),(a,a+len(opening),want))

    def test_syntax(self):
        for i,source in enumerate(["", "module", "module Case", "module Case use Lib",
                "module Case use Lib as", "module Case record R [a I32] end",
                "module Case variant V [] end", HEADER+") end", HEADER+"(2) end",
                HEADER.replace(" fx","")+"x end", HEADER.replace(" give","")+"x end",
                HEADER+"(get x ) end", HEADER+"(make I32 [x 1]) end"]):
            self.compare(f"syntax/{i}", source.encode(), "SL-P001")

    def test_depth(self):
        for count in (95,96):
            raw = (HEADER+"(neg "*count+"x"+")"*count+" end").encode()
            self.compare(f"depth/{count}", raw, "SL-V001" if count==96 else None)

    def test_appendix(self):
        # C rejects these Appendix A productions in the bootstrap profile.
        src = ("module Case pub const Limit:I32 := (add 1 2) end "
               "async proc Start in [] read [] edit [] fx [] out Unit do "
               "group do spawn task:Task<Unit> := (Work [] [] []) "
               "await done:Unit := task end give unit end")
        out = self.parse(src.encode(),True)
        self.assertEqual(out["tag"],"Parsed")
        nodes = out["values"][0]["nodes"]
        self.assertEqual([n["kind"] for n in nodes if n["kind"] in (106,109,135,126,127)],
                         [106,126,127,135,109])
        for bad in ["const N:I32 := end", "const N:I32 := 1", "async op F", "variant T [] end"]:
            self.assertEqual(self.parse(("module Case "+bad).encode(),True)["values"][0]["code"],"SL-P001")

    def test_lexical(self):
        self.assertEqual(self.parse(b"module Case \xff")["values"][0]["code"], "SL-L001")

    def graph(self, name, files, error=None):
        # C inserts one separator byte between sources in DFS discovery order.
        directory = self.work / name
        directory.mkdir()
        for module, raw in files.items():
            f = directory / (module.replace(".", "/")+".sun")
            f.parent.mkdir(exist_ok=True,parents=True)
            f.write_bytes(raw)
        raw = b"\n".join(files.values())
        ref = call(self.ref, directory/"App.sun", directory, "links").stdout
        result = self.parse(raw, entry="Bundle")
        data = result["values"][0]
        if error:
            self.assertEqual(result["tag"],"Failed")
            self.assertEqual(data["code"],error)
            ref = b" ".join(ref.split()[:4])
            actual = "E {code} {startByte} {endByte}".format(**data).encode()
        else:
            self.assertEqual(result["tag"],"Parsed",data.get("code"))
            tokens = data["tokens"]
            def span(i):
                t = tokens[i]
                return str(t["startByte"])+" "+str(t["endByte"])
            actual = "".join("L "+span(e["site"])+" "+span(e["target"])+"\n"
                             for e in sorted(data["links"],key=lambda e:e["site"])).encode()
            self.assertTrue(actual)
        self.assertEqual(actual, ref, name)
        self.rows.append(dict(name="graph/"+name,input=digest(raw),reference=digest(ref),
                              sunless=digest(actual),error=error,nodes=len(data.get("nodes",[]))))

    def test_graph(self):
        app = b"module App use Lib as L op F in [] read [] edit [] fx [] out I32 give (L.X) end"
        lib = b"module Lib op X in [] read [] edit [] fx [] out I32 give 1 end"
        self.graph("private", {"App":app,"Lib":lib}, "SL-I006")
        self.graph("cycle", {"App":app,"Lib":lib.replace(b"Lib",b"Lib use App as A")}, "SL-I003")
        self.graph("visible", {"App":app,"Lib":lib.replace(b"op X",b"pub op X")})
        self.graph("missing", {"App":app}, "SL-I001")
        self.graph("duplicate", {"App":app.replace(b"as L",b"as L use Lib as L"),"Lib":lib}, "SL-I004")
        self.graph("hiddenType", {"App":b"module App use Lib as L record Box [x:L.R] end",
                                 "Lib":b"module Lib record R [] end"}, "SL-I006")
        self.graph("engine", engine_sources())

    def test_permission(self):
        call(VM,"exec",self.mod,"Parse","input","false",expected=5)


if __name__ == "__main__":
    unittest.main(failfast=True)
