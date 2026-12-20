"""M4.2 CLI integration tests, including exit status and artifact publication."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
import jsonschema
from referencing import Registry, Resource

exe = Path(os.getenv("SUNLESS","./sunless")).resolve()
schema = json.loads(Path("spec/api/project.schema.json").read_text())
graph = json.loads(Path("spec/api/graph.schema.json").read_text())
registry = Registry().with_resource("graph.schema.json", Resource.from_contents(graph))
report = json.loads(Path("spec/diagnostics/report.schema.json").read_text())


class Project(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.dir = self.root/"Demo"
        self.cfg = self.dir/"Sunless.project"
        self.app = self.dir/"src/App.sun"
        self.cli("init", "Demo", cwd=self.root)

    def cli(self, *args, cwd=None, rc=0, error=None):
        p = subprocess.run([exe, *args], cwd=cwd or self.dir, capture_output=True,
                           timeout=8, text=True)
        self.assertEqual(p.returncode, rc, (args, p.stdout, p.stderr))
        self.assertNotIn("Sanitizer", p.stderr)
        self.assertNotIn("runtime error:", p.stderr)
        if error:
            self.assertIn(error, p.stderr)
        return p.stdout.strip()

    def info(self, cwd=None):
        obj = json.loads(self.cli("project", "--json", cwd=cwd))
        jsonschema.validate(obj, schema, registry=registry)
        return obj

    def bad(self, code, cwd=None):
        obj = json.loads(self.cli("check", "--json", rc=2 if code=="SL-J001" else 1, cwd=cwd))
        jsonschema.validate(obj, report)
        self.assertEqual(obj["diagnostics"][0]["code"], code, obj)
        return obj["diagnostics"][0]

    def test_init(self):
        self.assertIn("M4.2", self.cli("check"))
        self.assertEqual(self.cli("run"), "")
        self.assertEqual(self.info()["entryPoint"], "Main")
        self.cli("init","Demo",cwd=self.root,rc=2)
        self.cli("init","../Escape",cwd=self.root,rc=2)
        self.cli("check")

    def test_nearest(self):
        self.cli("init","Inner",cwd=self.app.parent)
        self.assertEqual(self.info(self.app.parent/"Inner/src")["name"], "Inner")
        self.assertEqual(self.info(self.app.parent)["name"], "Demo")

    def test_missing(self):
        self.bad("SL-J001",self.root)

    def test_manifest(self):
        original = self.cfg.read_text()
        for change in ["name Other","unknown key","edition 3","kind lib","# valid\njunk"]:
            self.cfg.write_text(original+change+"\n")
            self.assertGreater(self.bad("SL-J002")["span"]["line"],6)
        for text in ["",original.replace("edition 0.4","edition 0.5"),"a"*4097,original+"\0"]:
            self.cfg.write_text(text)
            self.bad("SL-J002")

    def test_path(self):
        original=self.cfg.read_text()
        for path in ["..", "/tmp", "src/../other", "src//x"]:
            self.cfg.write_text(original.replace("source src","source "+path))
            self.bad("SL-J002")
        self.cfg.write_text(original)
        self.app.unlink()
        self.bad("SL-J003")

    def test_symlinks(self):
        self.app.rename(self.dir/"other")
        self.app.symlink_to(self.dir/"other")
        self.bad("SL-J003")
        self.app.parent.rename(self.dir/"real")
        (self.dir/"src").symlink_to(self.dir/"real")
        self.bad("SL-J003")

    def test_nested(self):
        self.cfg.write_text(self.cfg.read_text().replace("src","code/src").replace("App","Test.App"))
        path=self.dir/"code/src/Test"
        path.mkdir(parents=True)
        (path/"App.sun").write_text(self.app.read_text().replace("module App","module Test.App"))
        info=self.info(path)
        self.assertEqual(info["output"],self.cli("build",cwd=path))
        self.assertTrue((self.dir/info["output"]).is_file())

    def test_main(self):
        orig=self.app.read_text()
        for code in [orig.replace("pub ",""),orig.replace("Main","Start"),
                     orig.replace("in []","in [x:I32]"),
                     orig.replace("proc","op").replace("  do",""),
                     orig.replace("I32","Bool").replace("give 0","give true")]:
            self.app.write_text(code)
            self.bad("SL-J004")
        self.cli("build",rc=1)
        self.assertFalse((self.dir/"build").exists())

    def test_status(self):
        orig=self.app.read_text()
        for n in [0,1,7,255,256,-1]:
            self.app.write_text(orig.replace("give 0",f"give {n}"))
            ok=0<=n<=255
            self.cli("run",rc=n if ok else 1,error=None if ok else "SL-J006")

    def test_lib(self):
        self.cli("init","Math","--lib",cwd=self.root)
        self.dir=self.root/"Math"
        self.assertIsNone(self.info()["entryPoint"])
        self.cli("run",rc=1,error="SL-J005")
        file=self.cli("build")
        self.assertEqual(self.cli("exec",file,"Identity","14"),"14")
        (self.dir/"src/Lib.sun").write_text("module Lib\npub record P [x:I32] end")
        self.assertIsNone(self.info()["output"])
        self.cli("build",rc=1,error="SL-J005")

    def test_artifact(self):
        name=self.cli("build")
        path=self.dir/name
        self.assertEqual(self.cli("build"), name)
        self.assertEqual(self.cli("exec",name,"Main"),"0")
        path.write_text("user data")
        self.cli("build",rc=2,error="SL-J007")
        self.assertEqual(path.read_text(),"user data")

    def test_destination(self):
        (self.dir/"build").symlink_to(self.root)
        self.cli("build",rc=2,error="SL-J007")
        self.assertFalse(list(self.root.glob("*.slb")))

    def test_snapshot(self):
        first=self.info()
        check=json.loads(self.cli("check","--json"))
        jsonschema.validate(check,report)
        self.assertEqual(check["snapshotId"],first["graph"]["snapshotId"])
        self.cfg.write_text(self.cfg.read_text()+"# comment\n")
        self.assertNotEqual(first["output"],self.info()["output"])

    def test_motion(self):
        shutil.copytree("examples/project", self.root/"Motion")
        self.dir=self.root/"Motion"
        info=self.info(self.dir/"Engine")
        self.assertEqual(len(info["graph"]["modules"]),5)
        self.cli("run")
        file=self.cli("build")
        self.assertEqual(self.cli("verify",file),"OK SLB2")
        self.assertEqual(self.cli("exec",file,"Main"),"0")
        math=self.dir/"Engine/Math.sun"
        math.write_text(math.read_text().replace("(mul v dt)","(add v dt)"))
        self.cli("run",rc=1)
        self.assertNotEqual(file,self.cli("build"))
        self.assertEqual(self.cli("exec",file,"Main"),"0")
        math.unlink()
        self.bad("SL-I001")

if __name__=="__main__":
    unittest.main()
