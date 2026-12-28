"""Describe a single operation and attach its public contract."""
import json
import os
from pathlib import Path
import subprocess
import sys

if __name__ == "__main__":
    root = Path(__file__).resolve().parents[1]
    result = subprocess.run([os.environ.get("SUNLESS", root / "sunless"),
                             "describe", *sys.argv[1:3]], stdout=subprocess.PIPE)
    if result.returncode:
        sys.exit(result.returncode)
    data = json.loads(result.stdout)
    rules = json.loads((root / "spec/api/rules.json").read_bytes())
    data["contract"] = rules[data["kind"]]
    if "--human" in sys.argv:
        print(data["name"], data["contract"]["rule"])
    else:
        print(json.dumps(data))
