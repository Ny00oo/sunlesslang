"""M6.3 token boundary parity for the reference and self-hosted checker."""
import json
import os
from pathlib import Path
import subprocess
import tempfile

from check_bundle import pack

VM = Path(os.getenv("SUNLESS","./sunless")).resolve()


def check():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        main = root / "App.sun"
        dep = root / "Dep.sun"
        checker = root / "check.slb"
        subprocess.run([VM,"build","compiler_sun/Check.sun",checker],check=True)
        for a,b in ((32768,3),(32769,3),(6,32769),(25000,24151),(25000,24152),(25000,24153)):
            main.write_text("module App use Dep as D " + "x "*(a-6))
            dep.write_text("module Dep " + "x "*(b-2))
            (root/"input").write_bytes(pack(main))
            ref = subprocess.run([VM,"check4","--json",main],capture_output=True)
            native = json.loads(ref.stdout)["diagnostics"][0]["code"]
            result = json.loads(subprocess.check_output([VM,"--steps","500000000","--allow-read",
                                                        root,"exec",checker,"Check","input"]))
            guest = result["values"][0]["values"][0]["code"]
            print(a,b,native,guest)
            expected = "SL-V001" if max(a,b)>32768 or a+b>=49152 else "SL-P001"
            if native!=expected or guest!=expected:
                raise ValueError("token limit mismatch")


if __name__=="__main__":
    check()
