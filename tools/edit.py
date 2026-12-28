"""Preview a checked replacement at an M1 expression path."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile


def preview(data, request):
    if hashlib.sha256(data).hexdigest() != request["snapshotId"]:
        raise ValueError("SL-E001 stale source")
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "preview.sun"

        def node(source):
            path.write_bytes(source)
            run = subprocess.run([os.getenv("SUNLESS", "./sunless"), "check", "--ast", path],
                                 capture_output=True)
            if run.returncode:
                raise ValueError("invalid edit")
            ops = json.loads(run.stdout)["operations"]
            expr = next(op["give"] for op in ops if op["name"] == request["operation"])
            for index in request["path"]:
                if not 0 <= index < len(expr["args"]):
                    raise ValueError("invalid path")
                expr = expr["args"][index]
            return expr

        before = node(data)
        start, end = before["start"], before["end"]
        if hashlib.sha256(data[start:end]).hexdigest() != request["expectedHash"]:
            raise ValueError("SL-E001 stale expression")
        text = request["replacement"].encode()
        result = data[:start] + text + data[end:]
        after = node(result)
        if (after["start"], after["end"], after["type"]) != (start, start+len(text), before["type"]):
            raise ValueError("expected one expression of the original type")
        return result
